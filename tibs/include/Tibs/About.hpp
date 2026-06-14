#pragma once

#include <string>
#include <string_view>

#include <Tibs/Version.hpp>

namespace Tibs::About
{

inline constexpr std::string_view kProjectName = "tibs";

inline constexpr std::string_view kProjectTagline =
  "Project & package manager for the melon build toolchain.";

inline constexpr std::string_view kProjectDescription =
  "tibs manages a native project's whole lifetime - creation,\n"
  "dependencies, build/run/test and teardown - driving the melon\n"
  "transpiler and CMake underneath. Dependencies are resolved by\n"
  "tibs itself (cache + lockfile + vendoring), not FetchContent.";

inline constexpr std::string_view kProjectURL = "https://github.com/nots1dd/tibs";

inline auto version_line() -> std::string
{
  return std::string{kProjectName} + " " + kVersion;
}

} // namespace Tibs::About
