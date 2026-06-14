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
//   - system / conan / vcpkg deps         -> find_package(<name> REQUIRED)
//
// Deterministic: same resolution -> identical output.
//
class DependencyPrelude
{
public:
  [[nodiscard]] static auto generate(const std::vector<ResolvedDependency>& resolved)
    -> std::string;

  static auto write(const std::filesystem::path& path,
                    const std::vector<ResolvedDependency>& resolved) -> void;
};

} // namespace Tibs::Package
