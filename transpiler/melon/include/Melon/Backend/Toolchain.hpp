#pragma once

#include <string>

namespace Melon
{

enum class CompilerKind
{
  GCC,
  Clang,
  MSVC
};

enum class PlatformKind
{
  Linux,
  Windows,
  MacOS
};

struct Toolchain
{
  CompilerKind compiler = CompilerKind::Clang;

  PlatformKind platform = PlatformKind::Linux;

  std::string c_compiler = "clang";

  std::string cxx_compiler = "clang++";
};

} // namespace Melon
