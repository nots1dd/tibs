#pragma once

#include <string>

#include <Melon/AST/PropertyNode.hpp>
#include <Melon/Lexer/SourceSpan.hpp>

namespace Melon
{

struct Define
{
  std::string value;

  Visibility visibility = Visibility::Default;

  SourceSpan span;
};

} // namespace Melon
