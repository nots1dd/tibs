#pragma once

#include <filesystem>

#include <Melon/Lexer/SourceSpan.hpp>

namespace Melon
{

struct SourceFile
{
  std::filesystem::path path;

  SourceSpan span;
};

} // namespace Melon
