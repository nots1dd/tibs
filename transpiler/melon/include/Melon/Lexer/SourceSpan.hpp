#pragma once

#include <Melon/Lexer/SourceLocation.hpp>

namespace Melon
{

struct SourceSpan
{
  SourceLocation begin;
  SourceLocation end;
};

} // namespace Melon
