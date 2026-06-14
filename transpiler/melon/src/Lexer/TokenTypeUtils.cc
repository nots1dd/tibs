#include <Melon/Lexer/TokenTypeUtils.hpp>

namespace Melon
{

auto token_type_to_string(TokenType type) -> std::string_view
{
  switch (type)
  {
    case TokenType::Identifier:
      return "Identifier";

    case TokenType::String:
      return "String";

    case TokenType::Number:
      return "Number";

    case TokenType::RawBlock:
      return "RawBlock";

    case TokenType::LBrace:
      return "LBrace";

    case TokenType::RBrace:
      return "RBrace";

    case TokenType::LBracket:
      return "LBracket";

    case TokenType::RBracket:
      return "RBracket";

    case TokenType::LParen:
      return "LParen";

    case TokenType::RParen:
      return "RParen";

    case TokenType::Comma:
      return "Comma";

    case TokenType::Colon:
      return "Colon";

    case TokenType::ColonColon:
      return "ColonColon";

    case TokenType::Equal:
      return "Equal";

    case TokenType::Bang:
      return "Bang";

    case TokenType::BangEqual:
      return "BangEqual";

    case TokenType::EqualEqual:
      return "EqualEqual";

    case TokenType::AmpAmp:
      return "AmpAmp";

    case TokenType::PipePipe:
      return "PipePipe";

    case TokenType::Less:
      return "Less";

    case TokenType::Greater:
      return "Greater";

    case TokenType::LessEqual:
      return "LessEqual";

    case TokenType::GreaterEqual:
      return "GreaterEqual";

    case TokenType::KeywordProject:
      return "KW:Project";

    case TokenType::KeywordExecutable:
      return "KW:Executable";

    case TokenType::KeywordStaticLibrary:
      return "KW:StaticLibrary";

    case TokenType::KeywordSharedLibrary:
      return "KW:SharedLibrary";

    case TokenType::KeywordNamespace:
      return "KW:Namespace";

    case TokenType::KeywordPublic:
      return "KW:Public";

    case TokenType::KeywordPrivate:
      return "KW:Private";

    case TokenType::KeywordInterface:
      return "KW:Interface";

    case TokenType::KeywordRaw:
      return "KW:Raw";

    case TokenType::KeywordIf:
      return "KW:If";

    case TokenType::KeywordElse:
      return "KW:Else";

    case TokenType::KeywordOption:
      return "KW:Option";

    case TokenType::KeywordLet:
      return "KW:Let";

    case TokenType::KeywordMessage:
      return "KW:Message";

    case TokenType::KeywordInclude:
      return "KW:Include";

    case TokenType::KeywordFetchContent:
      return "KW:FetchContent";

    case TokenType::KeywordPackage:
      return "KW:Package";

    case TokenType::KeywordTrue:
      return "KW:True";

    case TokenType::KeywordFalse:
      return "KW:False";

    case TokenType::KeywordAnd:
      return "KW:And";

    case TokenType::KeywordOr:
      return "KW:Or";

    case TokenType::KeywordNot:
      return "KW:Not";

    case TokenType::EndOfFile:
      return "EndOfFile";

    case TokenType::Invalid:
      return "Invalid";
  }

  return "Unknown";
}

} // namespace Melon
