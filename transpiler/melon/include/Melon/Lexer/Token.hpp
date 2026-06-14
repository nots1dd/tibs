#pragma once

#include "TokenType.hpp"
#include <Melon/Lexer/SourceSpan.hpp>
#include <string>

namespace Melon
{

struct Token
{
  TokenType   type;
  std::string lexeme;
  SourceSpan  span;
};

} // namespace Melon
