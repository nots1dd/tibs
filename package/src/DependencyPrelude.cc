#include <Tibs/Package/DependencyPrelude.hpp>

#include <array>
#include <fstream>
#include <sstream>
#include <vector>

#include <Tibs/Error.hpp>
#include <Tibs/Package/ConanSource.hpp>
#include <Tibs/Package/VcpkgSource.hpp>

namespace Tibs::Package
{

namespace
{

auto quote(const std::filesystem::path& path) -> std::string
{
  return "\"" + path.generic_string() + "\"";
}

//
// How a dep's source path is written into the prelude: relative to the project
// root when it lives inside the tree (vendored deps, in-tree path deps), so a
// committed prelude works on other machines; the absolute path otherwise
// (global-cache checkouts, outside path deps).
//
auto display_path(const std::filesystem::path& path, const std::filesystem::path& root)
  -> std::filesystem::path
{
  if (root.empty())
  {
    return path;
  }

  const auto relative = path.lexically_relative(root);

  if (relative.empty() || relative.native().starts_with(".."))
  {
    return path;
  }

  return relative;
}

//
// Best-effort discovery of a dependency's public header roots. Most C/C++ libs
// keep them under include/ (or single_include/, inc/); a lib whose headers sit
// at the repo root falls back to the root itself. This is what lets a consumer
// write `#include "ankerl/unordered_dense.h"` after simply adding the dep.
//
auto detect_include_dirs(const std::filesystem::path& source)
  -> std::vector<std::filesystem::path>
{
  std::vector<std::filesystem::path> dirs;

  std::error_code                     ec;
  constexpr std::array<const char*, 3> candidates{"include", "single_include", "inc"};

  for (const char* candidate : candidates)
  {
    const auto dir = source / candidate;
    if (std::filesystem::is_directory(dir, ec))
    {
      dirs.push_back(dir);
    }
  }

  if (dirs.empty() && !source.empty())
  {
    dirs.push_back(source); // headers live at the repo root
  }

  return dirs;
}

//
// Put a source dependency's header roots on the consuming project's include
// path. Directory-scoped (the prelude is include()d right after project(), so
// this reaches the targets melon defines below) and marked SYSTEM so the
// third-party headers don't trip the project's own warning flags. This is what
// makes a dependency's headers resolve without the consumer having to wire up an
// explicit link to the dep's CMake target.
//
auto emit_include_dirs(std::ostream& out, const std::vector<std::filesystem::path>& dirs,
                       const std::filesystem::path& root) -> void
{
  if (dirs.empty())
  {
    return;
  }

  out << "include_directories(SYSTEM";
  for (const auto& dir : dirs)
  {
    out << "\n    " << quote(display_path(dir, root));
  }
  out << "\n)\n";
}

//
// Emit a dependency as an INTERFACE target: the include dirs detected from its
// source tree, an optional set of libraries to link, and an ALIAS under the
// dep's link name when it differs from the concrete target. Shared by the
// header-only source deps (no libraries) and the native-cache packages
// (conan/vcpkg), whose shapes are identical apart from the library list.
//
auto emit_interface_target(std::ostream& out, const ResolvedDependency& dep,
                           const std::filesystem::path& root,
                           const std::vector<std::filesystem::path>& libraries) -> void
{
  const auto concrete = dep.name + "_tibs_iface";

  out << "add_library(" << concrete << " INTERFACE)\n";

  for (const auto& dir : detect_include_dirs(dep.source_path))
  {
    out << "target_include_directories(" << concrete << " INTERFACE "
        << quote(display_path(dir, root)) << ")\n";
  }

  for (const auto& library : libraries)
  {
    out << "target_link_libraries(" << concrete << " INTERFACE "
        << quote(display_path(library, root)) << ")\n";
  }

  if (!dep.link_target.empty() && dep.link_target != concrete)
  {
    out << "add_library(" << dep.link_target << " ALIAS " << concrete << ")\n";
  }
}

//
// A header-only dependency exposes itself through an INTERFACE target so it can
// also be linked explicitly.
//
auto emit_header_only(std::ostream& out, const ResolvedDependency& dep,
                      const std::filesystem::path& root) -> void
{
  emit_interface_target(out, dep, root, {});
}

//
// A package found in the conan cache or a vcpkg installed tree: exposed as an
// INTERFACE target carrying the package's include dirs and libraries, so the
// consumer links it like any other dependency (and can #include its headers).
//
auto emit_native_package(std::ostream& out, const ResolvedDependency& dep,
                         const std::filesystem::path& root) -> void
{
  //
  // For conan the package folder is private (all its libraries belong to the
  // package); for vcpkg the triplet lib/ is shared, so only libraries matching
  // the port name are linked.
  //
  const auto libraries = dep.kind == SourceKind::Conan
                           ? ConanSource::detect_libraries(dep.source_path)
                           : VcpkgSource::detect_libraries(dep.source_path, dep.name);

  emit_interface_target(out, dep, root, libraries);
}

auto emit_one(std::ostream& out, const ResolvedDependency& dep,
              const std::filesystem::path& root) -> void
{
  out << "\n# --- " << dep.name << " (" << to_string(dep.kind) << ") ---\n";

  //
  // Whether we have an on-disk source tree whose headers we should expose to the
  // consuming project (set for every source/cached path below).
  //
  bool expose_headers = false;

  const auto add_subdirectory = [&]
  {
    out << "add_subdirectory(" << quote(display_path(dep.source_path, root)) << " "
        << "\"${CMAKE_BINARY_DIR}/_tibs/" << dep.name << "\" EXCLUDE_FROM_ALL)\n";
  };

  switch (dep.kind)
  {
    case SourceKind::Git:
    case SourceKind::Path:
      if (dep.is_cmake_project)
      {
        add_subdirectory();
      }
      else
      {
        emit_header_only(out, dep, root);
      }
      expose_headers = true;
      break;

    case SourceKind::System:
      //
      // Prefer a tibs-managed copy when the resolver found one in the .tibs
      // cache (source_path set on a System dep): build it from source instead of
      // the system find_package, so .tibs wins over a system-wide install.
      //
      if (!dep.source_path.empty() && dep.is_cmake_project)
      {
        out << "# preferring .tibs cache over system find_package\n";
        add_subdirectory();
        expose_headers = true;
      }
      else
      {
        out << "find_package(" << dep.name << " REQUIRED)\n";
      }
      break;

    case SourceKind::Conan:
    case SourceKind::Vcpkg:
      //
      // The resolver probes the native package manager's local cache for
      // explicitly-declared conan/vcpkg deps. A found package (source_path set)
      // is wired straight from that cache; only a miss falls back to
      // find_package (which assumes the package is on CMAKE_PREFIX_PATH, e.g.
      // after a conan install or a vcpkg toolchain).
      //
      if (!dep.source_path.empty())
      {
        emit_native_package(out, dep, root);
        expose_headers = true;
      }
      else
      {
        out << "# resolved via " << to_string(dep.kind) << " (" << dep.source_url
            << ") — not in the local cache, using find_package\n";
        out << "find_package(" << dep.name << " REQUIRED)\n";
      }
      break;
  }

  //
  // For an add_subdirectory'd dep, its CMake target carries the include dirs
  // through its INTERFACE — but only for targets that *link* it. Many users just
  // add a dep and #include its header, so we additionally surface the detected
  // header roots project-wide. Harmless duplication for the header-only case.
  //
  if (expose_headers && !dep.source_path.empty())
  {
    emit_include_dirs(out, detect_include_dirs(dep.source_path), root);
  }
}

} // namespace

auto DependencyPrelude::generate(const std::vector<ResolvedDependency>& resolved) -> std::string
{
  return generate(resolved, {});
}

auto DependencyPrelude::generate(const std::vector<ResolvedDependency>& resolved,
                                 const std::filesystem::path& root) -> std::string
{
  std::ostringstream out;

  out << "# ============================================================\n";
  out << "#  Generated by tibs — DO NOT EDIT.\n";
  out << "#  Dependency prelude: makes resolved third-party targets\n";
  out << "#  available. Regenerated on every `tibs build`.\n";
  out << "# ============================================================\n";

  if (resolved.empty())
  {
    out << "# (no dependencies)\n";
  }

  for (const auto& dep : resolved)
  {
    emit_one(out, dep, root);
  }

  return out.str();
}

auto DependencyPrelude::write(const std::filesystem::path& path,
                              const std::vector<ResolvedDependency>& resolved) -> void
{
  std::error_code ec;
  std::filesystem::create_directories(path.parent_path(), ec);

  //
  // The prelude lives at <root>/_tibs/dependencies.cmake; paths pointing inside
  // the project (vendored deps) are emitted relative to that root so a
  // committed prelude stays valid on other machines.
  //
  const auto contents = generate(resolved, path.parent_path().parent_path());

  //
  // cmake include()s this file, so a rewrite with a fresh mtime would force a
  // full reconfigure on the next build. The output is deterministic, so skip
  // the write when it would be byte-identical to what is already on disk.
  //
  {
    std::ifstream      existing(path, std::ios::binary);
    std::ostringstream current;
    current << existing.rdbuf();

    if (existing && current.str() == contents)
    {
      return;
    }
  }

  std::ofstream stream(path);

  if (!stream)
  {
    throw TibsError("failed to write dependency prelude '" + path.string() + "'");
  }

  stream << contents;
}

} // namespace Tibs::Package
