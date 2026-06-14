#pragma once

#include <string>
#include <string_view>

#include <Melon/Config/Version.hpp>

namespace Melon::About
{

inline constexpr std::string_view kProjectName = "melon";

inline constexpr std::string_view kProjectTagline =
  "Modern declarative frontend for C/C++ build systems for native builds.";

inline constexpr std::string_view kProjectDescription =
  R"(Melon is a declarative build DSL and transpiler that lowers
  human-friendly target descriptions into modern, target-based
  CMake and other native build systems. It is not a replacement for build systems, compilers, linkers,
  or package managers - it is the readable frontend that drives
  them.)";

inline constexpr std::string_view kProjectURL =
  "https://github.com/nots1dd/tibs";

inline auto version_line() -> std::string
{
  return std::string{kProjectName} + " " + MELON_VERSION_STRING;
}

} // namespace Melon::About
