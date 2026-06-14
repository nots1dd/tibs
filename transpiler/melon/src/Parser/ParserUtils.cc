#include <Melon/Lexer/TokenTypeUtils.hpp>
#include <Melon/Parser/ParserUtils.hpp>

namespace Melon
{

auto token_to_debug_string(const Token& token) -> std::string
{
  std::string result;

  result += token_type_to_string(token.type);

  if (!token.lexeme.empty())
  {
    result += " ('";
    result += token.lexeme;
    result += "')";
  }

  return result;
}

} // namespace Melon
