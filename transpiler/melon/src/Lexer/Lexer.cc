#include <Melon/Lexer/Lexer.hpp>

#include <cctype>
#include <charconv>
#include <cstdint>
#include <system_error>
#include <unordered_map>

#include <Melon/Diagnostics/DiagnosticBuilder.hpp>
#include <Melon/Diagnostics/ErrorCodes.hpp>

namespace Melon
{

static const std::unordered_map<std::string, TokenType> KEYWORDS = {
  {"project", TokenType::KeywordProject},
  {"executable", TokenType::KeywordExecutable},
  {"static_library", TokenType::KeywordStaticLibrary},
  {"shared_library", TokenType::KeywordSharedLibrary},
  {"public", TokenType::KeywordPublic},
  {"private", TokenType::KeywordPrivate},
  {"interface", TokenType::KeywordInterface},
  {"raw", TokenType::KeywordRaw},
  {"if", TokenType::KeywordIf},
  {"else", TokenType::KeywordElse},
  {"option", TokenType::KeywordOption},
  {"let", TokenType::KeywordLet},
  {"message", TokenType::KeywordMessage},
  {"dependency", TokenType::KeywordDependency},
  {"check", TokenType::KeywordCheck},
  {"generate", TokenType::KeywordGenerate},
  {"test", TokenType::KeywordTest},
  {"subdir", TokenType::KeywordSubdir},
  {"install_headers", TokenType::KeywordInstallHeaders},
  {"install_data", TokenType::KeywordInstallData},
  {"true", TokenType::KeywordTrue},
  {"false", TokenType::KeywordFalse},
  {"and", TokenType::KeywordAnd},
  {"or", TokenType::KeywordOr},
  {"not", TokenType::KeywordNot}};

Lexer::Lexer(std::string source)
    : m_source(std::move(source))
{
}

auto Lexer::tokenize() -> std::vector<Token>
{
  std::vector<Token> tokens;

  while (!is_at_end())
  {
    skip_whitespace();

    if (is_at_end())
    {
      break;
    }

    begin_token();

    char c = peek();

    switch (c)
    {
      case '{':
        advance();
        tokens.push_back(make_token(TokenType::LBrace, "{"));
        break;

      case '}':
        advance();
        tokens.push_back(make_token(TokenType::RBrace, "}"));
        break;

      case '[':
        advance();
        tokens.push_back(make_token(TokenType::LBracket, "["));
        break;

      case ']':
        advance();
        tokens.push_back(make_token(TokenType::RBracket, "]"));
        break;

      case '(':
        advance();
        tokens.push_back(make_token(TokenType::LParen, "("));
        break;

      case ')':
        advance();
        tokens.push_back(make_token(TokenType::RParen, ")"));
        break;

      case ',':
        advance();
        tokens.push_back(make_token(TokenType::Comma, ","));
        break;

      case ':':
        advance();
        tokens.push_back(make_token(TokenType::Colon, ":"));
        break;

      case '.':
        advance();
        tokens.push_back(make_token(TokenType::Dot, "."));
        break;

      case '+':
        advance();
        tokens.push_back(make_token(TokenType::Plus, "+"));
        break;

      case '=':
        if (peek(1) == '=')
        {
          advance();
          advance();
          tokens.push_back(make_token(TokenType::EqualEqual, "=="));
        }
        else
        {
          advance();
          tokens.push_back(make_token(TokenType::Equal, "="));
        }
        break;

      case '!':
        if (peek(1) == '=')
        {
          advance();
          advance();
          tokens.push_back(make_token(TokenType::BangEqual, "!="));
        }
        else
        {
          advance();
          tokens.push_back(make_token(TokenType::Bang, "!"));
        }
        break;

      case '<':
        if (peek(1) == '=')
        {
          advance();
          advance();
          tokens.push_back(make_token(TokenType::LessEqual, "<="));
        }
        else
        {
          advance();
          tokens.push_back(make_token(TokenType::Less, "<"));
        }
        break;

      case '>':
        if (peek(1) == '=')
        {
          advance();
          advance();
          tokens.push_back(make_token(TokenType::GreaterEqual, ">="));
        }
        else
        {
          advance();
          tokens.push_back(make_token(TokenType::Greater, ">"));
        }
        break;

      case '&':
        if (peek(1) == '&')
        {
          advance();
          advance();
          tokens.push_back(make_token(TokenType::AmpAmp, "&&"));
        }
        else
        {
          advance();

          emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::UnexpectedCharacter)
                 .primary(current_span(), "unexpected '&'")
                 .help("use '&&' for logical AND, or 'and' as a keyword")
                 .build());

          tokens.push_back(make_invalid_token("&"));
        }
        break;

      case '|':
        if (peek(1) == '|')
        {
          advance();
          advance();
          tokens.push_back(make_token(TokenType::PipePipe, "||"));
        }
        else
        {
          advance();

          emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::UnexpectedCharacter)
                 .primary(current_span(), "unexpected '|'")
                 .help("use '||' for logical OR, or 'or' as a keyword")
                 .build());

          tokens.push_back(make_invalid_token("|"));
        }
        break;

      case '"':
        tokens.push_back(lex_string());
        break;

      case '#':
        skip_line_comment();
        break;

      case '/':
      {
        if (peek(1) == '/')
        {
          skip_line_comment();

          break;
        }

        advance();

        emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::UnexpectedCharacter)
               .primary(current_span(), "unexpected character here")
               .help("comments must begin with '#' or '//'")
               .build());

        tokens.push_back(make_invalid_token("/"));

        break;
      }

      default:
      {
        if (is_identifier_start(c))
        {
          auto token = lex_identifier();

          tokens.push_back(token);

          if (token.type == TokenType::KeywordRaw)
          {
            skip_whitespace();

            //
            // v2: `raw <backend-tag> { ... }`. The tag lexes as an ordinary
            // identifier token; the parser validates it. A `{` immediately
            // after `raw` (v1 style, no tag) still lexes the block so the
            // parser can emit a targeted "missing backend tag" diagnostic
            // instead of a generic parse error.
            //

            if (!is_at_end() && is_identifier_start(peek()))
            {
              tokens.push_back(lex_identifier());

              skip_whitespace();
            }

            if (!is_at_end() && peek() == '{')
            {
              begin_token();
              tokens.push_back(lex_raw_block());
            }
          }

          break;
        }

        if (is_digit(c))
        {
          tokens.push_back(lex_number());

          break;
        }

        std::string invalid(1, advance());

        emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::UnexpectedCharacter)
               .primary(current_span(), "unexpected character here")
               .help("remove the character or use valid syntax")
               .build());

        tokens.push_back(make_invalid_token(invalid));

        break;
      }
    }
  }

  begin_token();

  tokens.push_back(make_token(TokenType::EndOfFile, ""));

  return tokens;
}

auto Lexer::diagnostics() const -> const std::vector<Diagnostic>& { return m_diagnostics; }

auto Lexer::current_location() const -> SourceLocation
{
  return SourceLocation{.index = m_current, .line = m_line, .column = m_column};
}

auto Lexer::current_span() const -> SourceSpan
{
  return SourceSpan{.begin = m_token_start, .end = current_location()};
}

void Lexer::begin_token() { m_token_start = current_location(); }

auto Lexer::is_at_end() const -> bool { return m_current >= m_source.size(); }

auto Lexer::peek(size_t offset) const -> char
{
  size_t index = m_current + offset;

  if (index >= m_source.size())
  {
    return '\0';
  }

  return m_source[index];
}

auto Lexer::advance() -> char
{
  if (is_at_end())
  {
    return '\0';
  }

  char c = m_source[m_current++];

  //
  // CRLF normalization
  //

  if (c == '\r')
  {
    if (peek() == '\n')
    {
      ++m_current;
    }

    ++m_line;

    m_column = 1;
  }
  else if (c == '\n')
  {
    ++m_line;

    m_column = 1;
  }
  else
  {
    ++m_column;
  }

  return c;
}

void Lexer::skip_whitespace()
{
  while (!is_at_end())
  {
    switch (peek())
    {
      case ' ':
      case '\t':
      case '\r':
      case '\n':
        advance();
        break;

      default:
        return;
    }
  }
}

void Lexer::skip_line_comment()
{
  while (!is_at_end() && peek() != '\n')
  {
    advance();
  }
}

auto Lexer::lex_string() -> Token
{
  const auto string_begin = current_location();

  advance();

  std::string value;

  while (!is_at_end())
  {
    char c = peek();

    //
    // newline before close
    //

    if (c == '\n')
    {
      emit(
        DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::UnterminatedString)
          .primary({.begin = string_begin, .end = current_location()}, "string literal begins here")
          .help("terminate the string with '\"'")
          .fixit({.begin = current_location(), .end = current_location()}, "\"")
          .build());

      return make_invalid_token(value);
    }

    //
    // closing quote
    //

    if (c == '"')
    {
      advance();

      return make_token(TokenType::String, value);
    }

    //
    // escape sequences
    //

    if (c == '\\')
    {
      advance();

      if (is_at_end())
      {
        break;
      }

      char escaped = advance();

      switch (escaped)
      {
        case 'n':
          value += '\n';
          break;

        case 't':
          value += '\t';
          break;

        case 'r':
          value += '\r';
          break;

        case '\\':
          value += '\\';
          break;

        case '"':
          value += '"';
          break;

        case '$':
          //
          // keep both bytes: the parser's interpolation splitter needs to
          // distinguish `\$` (literal) from `${` (interpolation) and turns
          // `\$` into a plain '$' itself.
          //
          value += '\\';
          value += '$';
          break;

        default:
        {
          emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::InvalidEscapeSequence)
                 .primary({.begin = current_location(), .end = current_location()},
                          "invalid escape '\\" + std::string(1, escaped) + "'")
                 .help(R"(valid escapes are: \n, \t, \r, \\, \", \$)")
                 .build());

          value += escaped;

          break;
        }
      }

      continue;
    }

    value += advance();
  }

  //
  // eof before close
  //

  emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::UnterminatedString)
         .primary({.begin = string_begin, .end = current_location()}, "string literal begins here")
         .help("terminate the string with '\"'")
         .fixit({.begin = current_location(), .end = current_location()}, "\"")
         .build());

  return make_invalid_token(value);
}

auto Lexer::lex_number() -> Token
{
  std::string value;

  while (!is_at_end() && is_digit(peek()))
  {
    value += advance();
  }

  //
  // validate the literal fits in int64_t at lex time so downstream code can
  // assume a Number token is convertible. We still emit the token (with the
  // raw lexeme) on overflow so parser recovery sees a Number where one was
  // expected; the parser clamps the AST value to 0 in that case.
  //

  std::int64_t parsed = 0;

  const auto* begin = value.data();
  const auto* end   = begin + value.size();

  const auto conv = std::from_chars(begin, end, parsed);

  if (conv.ec == std::errc::result_out_of_range)
  {
    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::IntegerLiteralOutOfRange)
           .primary(current_span(), "integer literal '" + value + "' does not fit in int64_t")
           .help("use a smaller literal or move the value into a raw block")
           .build());
  }

  return make_token(TokenType::Number, value);
}

auto Lexer::lex_identifier() -> Token
{
  std::string value;

  while (!is_at_end())
  {
    char c = peek();

    if (!is_identifier_character(c))
    {
      break;
    }

    value += advance();
  }

  auto it = KEYWORDS.find(value);

  if (it != KEYWORDS.end())
  {
    return make_token(it->second, value);
  }

  return make_token(TokenType::Identifier, value);
}

auto Lexer::lex_raw_block() -> Token
{
  advance();

  size_t      depth = 1;
  std::string value;

  while (!is_at_end())
  {
    char c = advance();

    if (c == '{')
    {
      ++depth;
      value += c;

      continue;
    }

    if (c == '}')
    {
      --depth;

      if (depth == 0)
      {
        return make_token(TokenType::RawBlock, value);
      }

      value += c;

      continue;
    }

    value += c;
  }

  emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedClosingBrace)
         .primary(current_span(), "raw block is missing closing '}'")
         .help("close the raw block")
         .build());

  return make_invalid_token(value);
}

auto Lexer::make_token(TokenType type, const std::string& lexeme) -> Token
{
  return Token{.type = type, .lexeme = lexeme, .span = current_span()};
}

auto Lexer::make_invalid_token(const std::string& lexeme) -> Token
{
  return make_token(TokenType::Invalid, lexeme);
}

auto Lexer::is_identifier_start(char c) -> bool
{
  return std::isalpha(static_cast<unsigned char>(c)) || c == '_';
}

auto Lexer::is_identifier_character(char c) -> bool
{
  return std::isalnum(static_cast<unsigned char>(c)) || c == '_';
}

auto Lexer::is_digit(char c) -> bool { return std::isdigit(static_cast<unsigned char>(c)); }

void Lexer::emit(Diagnostic diagnostic) { m_diagnostics.push_back(std::move(diagnostic)); }

} // namespace Melon
