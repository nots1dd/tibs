#pragma once

#include <filesystem>
#include <vector>

#include <Tibs/Package/ResolvedDependency.hpp>

namespace Tibs::Package
{

//
// Emits the CMake "dependency prelude" — a generated file that makes every
// resolved dependency available as a linkable target, WITHOUT CMake
// FetchContent. The project's generated CMakeLists.txt include()s it right
// after project(), so deps are defined before the targets that link them.
//
//   - source deps with a CMakeLists.txt  -> add_subdirectory(<cache/path>)
//   - header-only source deps            -> synthesised INTERFACE target
//   - system / conan / vcpkg deps         -> find_package(<name> REQUIRED),
//       or a native-cache INTERFACE target when the resolver found the package
//       in the conan cache / vcpkg installed tree
//
// Paths pointing inside the project tree (vendored deps) are emitted relative
// to the project root, so a committed prelude stays valid on other machines;
// cache checkouts outside the tree keep their absolute paths.
//
// Deterministic: same resolution -> identical output.
//
class DependencyPrelude
{
public:
  //
  // Emit the prelude with absolute paths (testing / tooling view).
  //
  [[nodiscard]] static auto generate(const std::vector<ResolvedDependency>& resolved)
    -> std::string;

  //
  // Emit the prelude for a project rooted at `root`: paths under `root` become
  // relative, everything else stays absolute.
  //
  [[nodiscard]] static auto generate(const std::vector<ResolvedDependency>& resolved,
                                     const std::filesystem::path& root) -> std::string;

  //
  // Write the prelude to `path` (conventionally <root>/_tibs/dependencies.cmake;
  // the root is derived from `path`). Byte-identical content is not rewritten,
  // so unchanged preludes don't force a CMake reconfigure.
  //
  static auto write(const std::filesystem::path& path,
                    const std::vector<ResolvedDependency>& resolved) -> void;
};

} // namespace Tibs::Package
