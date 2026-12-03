#include <Tibs/Project/BuildDriver.hpp>

#include <chrono>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <string_view>

#include <Melon/Diagnostics/ANSI.hpp>

#include <Tibs/Console.hpp>
#include <Tibs/Error.hpp>
#include <Tibs/Package/DependencyPrelude.hpp>
#include <Tibs/Package/Lockfile.hpp>
#include <Tibs/Package/Resolver.hpp>
#include <Tibs/Package/Vendor.hpp>
#include <Tibs/Process.hpp>
#include <Tibs/Project/MelonDriver.hpp>

namespace Tibs::Project
{

namespace
{

constexpr const char* kPreludeRelative = "_tibs/dependencies.cmake";

auto read_file(const std::filesystem::path& path) -> std::string
{
  std::ifstream stream(path, std::ios::binary);

  if (!stream)
  {
    return {};
  }

  std::ostringstream buffer;
  buffer << stream.rdbuf();

  return buffer.str();
}

auto write_cmakelists(const Workspace& workspace, const std::string& contents) -> void
{
  const auto path = workspace.root / "CMakeLists.txt";

  //
  // Skip the write when the generated CMake is byte-identical to what is already
  // on disk: rewriting it would bump the mtime and make cmake re-run its whole
  // configure step on the next build for no reason. The output is deterministic,
  // so an identical compare is safe.
  //
  if (read_file(path) == contents)
  {
    return;
  }

  std::ofstream stream(path);

  if (!stream)
  {
    throw TibsError("failed to write '" + path.string() + "'");
  }

  stream << contents;
}

//
// Human-friendly elapsed time: sub-second to 2 d.p. ("0.05s"), otherwise 1 d.p.
//
auto format_elapsed(double seconds) -> std::string
{
  std::ostringstream out;
  out << std::fixed << std::setprecision(seconds < 1.0 ? 2 : 1) << seconds << 's';

  return out.str();
}

//
// The CMAKE_BUILD_TYPE baked into an existing build tree, read from its cache.
// Empty when the tree is not configured. Lets us skip the (re-)configure step on
// warm builds: ninja's own regeneration rule re-runs cmake when CMakeLists or the
// prelude actually change, so an explicit configure is only needed for the first
// build or when the requested build type differs from what is cached.
//
auto cached_build_type(const std::filesystem::path& build_dir) -> std::string
{
  std::ifstream cache(build_dir / "CMakeCache.txt");

  if (!cache)
  {
    return {};
  }

  constexpr std::string_view key = "CMAKE_BUILD_TYPE:";

  std::string line;
  while (std::getline(cache, line))
  {
    if (line.rfind(key, 0) == 0)
    {
      const auto eq = line.find('=');

      return eq == std::string::npos ? std::string{} : line.substr(eq + 1);
    }
  }

  return {};
}

//
// Splice an include() of the dependency prelude into melon's generated CMake,
// immediately after the project() command (find_package / add_subdirectory must
// run inside a project() scope, and before the targets that link the deps).
//
auto inject_prelude_include(const std::string& cmake_text) -> std::string
{
  const std::string include_line =
    std::string("\ninclude(\"${CMAKE_CURRENT_SOURCE_DIR}/") + kPreludeRelative +
    "\")  # tibs dependency prelude\n";

  std::istringstream in(cmake_text);
  std::ostringstream out;
  std::string        line;
  bool               injected = false;

  while (std::getline(in, line))
  {
    out << line << '\n';

    if (!injected && line.rfind("project(", 0) == 0)
    {
      out << include_line;
      injected = true;
    }
  }

  if (!injected)
  {
    //
    // No project() line found (unexpected for melon output); prepend so the
    // include still takes effect rather than silently dropping deps.
    //
    return include_line + cmake_text;
  }

  return out.str();
}

auto looks_executable(const std::filesystem::path& path) -> bool
{
  std::error_code ec;

  if (!std::filesystem::is_regular_file(path, ec))
  {
    return false;
  }

  const auto extension = path.extension().string();

  if (extension == ".a" || extension == ".so" || extension == ".o" || extension == ".cmake")
  {
    return false;
  }

  const auto perms = std::filesystem::status(path, ec).permissions();

  return (perms & std::filesystem::perms::owner_exec) != std::filesystem::perms::none;
}

//
// Locate the executable to run. Convention: a target named after the project,
// sitting at the top of the build tree (where melon's single-file CMakeLists
// places it). Falls back to scanning the build root for a lone executable.
//
auto find_executable(const Workspace& workspace, const Manifest& manifest)
  -> std::filesystem::path
{
  const auto preferred = workspace.build_dir / manifest.project.name;

  if (looks_executable(preferred))
  {
    return preferred;
  }

  std::vector<std::filesystem::path> candidates;
  std::error_code                    ec;

  for (const auto& entry : std::filesystem::directory_iterator(workspace.build_dir, ec))
  {
    if (looks_executable(entry.path()))
    {
      candidates.push_back(entry.path());
    }
  }

  if (candidates.size() == 1)
  {
    return candidates.front();
  }

  if (candidates.empty())
  {
    throw TibsError("no runnable executable found in '" + workspace.build_dir.string() + "'");
  }

  throw TibsError("multiple executables in '" + workspace.build_dir.string() +
                  "'; expected one named '" + manifest.project.name + "'");
}

} // namespace

auto BuildDriver::build(const Workspace& workspace, const Manifest& manifest,
                        const BuildOptions& options) -> void
{
  const auto melon_file = workspace.root / manifest.project.build_file;

  if (!std::filesystem::exists(melon_file))
  {
    throw TibsError("build file '" + melon_file.string() + "' not found (set [project].build)");
  }

  const auto  start  = std::chrono::steady_clock::now();
  const char* config = options.release ? "release" : "debug";

  Console::rail_open(manifest.project.name + " (" + config + ")");

  //
  // Resolve dependencies first: fetch/canonicalise, pin in tibs.lock and emit
  // the CMake prelude the generated build will include().
  //
  bool has_dependencies = false;

  if (!manifest.dependencies.empty())
  {
    const auto count = manifest.dependencies.size();

    Console::status("Resolving", std::to_string(count) + (count == 1 ? " dependency" : " dependencies"),
                    Melon::ANSI::Cyan);

    //
    // Reuse the pins in tibs.lock so an unchanged git dep skips its network
    // round-trip (git ls-remote); a changed spec falls back to a fresh resolve.
    // The resolver also prefers in-tree vendored copies (deps/<name>) when
    // present, so a vendored project builds offline straight from its own tree.
    //
    const auto locked = Package::Lockfile::read(workspace.lockfile_path);
    const auto resolved =
      Package::Resolver::resolve(manifest.dependencies, workspace.root, locked);

    Package::Lockfile::write(workspace.lockfile_path, resolved);
    Package::DependencyPrelude::write(workspace.root / kPreludeRelative, resolved);

    Console::status("Locked", std::to_string(resolved.size()) +
                                (resolved.size() == 1 ? " package" : " packages") + " → tibs.lock");

    has_dependencies = true;
  }

  //
  // The melon transpile is the prominent step: a cyan (melon-brand) status and
  // melon's own un-dimmed diagnostics, set against the dark-gray cmake/ninja
  // output below.
  //
  Console::status("Transpiling", manifest.project.build_file + " → CMakeLists.txt",
                  Melon::ANSI::Cyan);

  auto cmake_text = MelonDriver::transpile_cmake(
    melon_file, {.cpp_standard = manifest.project.cpp_standard});

  if (has_dependencies)
  {
    cmake_text = inject_prelude_include(cmake_text);
  }

  write_cmakelists(workspace, cmake_text);

  //
  // Only (re-)configure when necessary: a fresh build tree or a build-type
  // change. Otherwise the cmake re-run below (ninja) regenerates on demand from
  // any CMakeLists/prelude change, so an explicit configure is wasted work.
  //
  const std::string build_type = options.release ? "Release" : "Debug";

  if (cached_build_type(workspace.build_dir) != build_type)
  {
    Console::status("Configuring", workspace.build_dir.filename().string() + "/",
                    Melon::ANSI::Blue);

    std::vector<std::string> configure{
      "cmake",
      "-S", workspace.root.string(),
      "-B", workspace.build_dir.string(),
      "-G", "Ninja",
      "-DCMAKE_BUILD_TYPE=" + build_type,
    };

    if (!Process::run(configure, std::nullopt, /*dim=*/true).ok())
    {
      throw TibsError("cmake configuration failed");
    }
  }

  Console::status("Compiling", manifest.project.name, Melon::ANSI::Yellow);

  if (!Process::run({"cmake", "--build", workspace.build_dir.string()}, std::nullopt, /*dim=*/true)
         .ok())
  {
    throw TibsError("build failed");
  }

  const std::chrono::duration<double> elapsed = std::chrono::steady_clock::now() - start;

  Console::rail_close("Finished",
                      std::string(config) + " build in " + format_elapsed(elapsed.count()));
}

auto BuildDriver::run(const Workspace& workspace, const Manifest& manifest,
                      const BuildOptions& options, const std::vector<std::string>& args) -> int
{
  build(workspace, manifest, options);

  const auto executable = find_executable(workspace, manifest);

  std::vector<std::string> argv{executable.string()};
  argv.insert(argv.end(), args.begin(), args.end());

  Console::status("Running", executable.filename().string(), Melon::ANSI::Cyan,
                  Console::glyph::arrow());

  return Process::run(argv, workspace.root).exit_code;
}

auto BuildDriver::test(const Workspace& workspace, const Manifest& manifest,
                       const BuildOptions& options) -> int
{
  build(workspace, manifest, options);

  Console::status("Testing", manifest.project.name, Melon::ANSI::Magenta);

  return Process::run({"ctest", "--test-dir", workspace.build_dir.string(), "--output-on-failure"},
                      std::nullopt, /*dim=*/true)
    .exit_code;
}

} // namespace Tibs::Project
