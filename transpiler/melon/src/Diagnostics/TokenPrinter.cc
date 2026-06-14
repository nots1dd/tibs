#include <Melon/Diagnostics/TokenPrinter.hpp>
#include <Melon/Lexer/TokenTypeUtils.hpp>
#include <iomanip>
#include <string>

namespace Melon
{

static auto escape_string_for_debug(const std::string& input) -> std::string
{
  std::string escaped;

  for (char c : input)
  {
    switch (c)
    {
      case '\n':
        escaped += "\\n";
        break;

      case '\t':
        escaped += "\\t";
        break;

      case '\r':
        escaped += "\\r";
        break;

      case '\"':
        escaped += "\\\"";
        break;

      case '\\':
        escaped += "\\\\";
        break;

      case '\0':
        escaped += "\\0";
        break;

      default:
        escaped += c;
        break;
    }
  }

  return escaped;
}

auto print_token(std::ostream& stream, const Token& token) -> void
{
  const std::string escaped_lexeme = escape_string_for_debug(token.lexeme);

  stream << std::left

         << std::setw(24) << token_type_to_string(token.type)

         << " | "

         << std::setw(32) << ("\"" + escaped_lexeme + "\"")

         << " | "

         << token.span.begin.line << ':' << token.span.begin.column

         << " -> "

         << token.span.end.line << ':' << token.span.end.column

         << '\n';
}

} // namespace Melon
