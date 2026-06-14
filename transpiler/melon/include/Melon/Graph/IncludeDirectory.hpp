#pragma once

#include <filesystem>
#include <Melon/Lexer/SourceSpan.hpp>
#include <Melon/AST/PropertyNode.hpp>

namespace Melon
{

struct IncludeDirectory
{
  std::filesystem::path path;

  Visibility visibility = Visibility::Default;

  SourceSpan span;
};

} // namespace Melon
