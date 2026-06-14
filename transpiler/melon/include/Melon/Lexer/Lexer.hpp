#pragma once

#include <string>
#include <vector>

#include <Melon/Diagnostics/Diagnostic.hpp>

#include <Melon/Lexer/SourceLocation.hpp>
#include <Melon/Lexer/SourceSpan.hpp>
#include <Melon/Lexer/Token.hpp>

namespace Melon
{

class Lexer
{
public:
  explicit Lexer(std::string source);

  auto tokenize() -> std::vector<Token>;

  [[nodiscard]] auto diagnostics() const -> const std::vector<Diagnostic>&;

private:
  [[nodiscard]] auto is_at_end() const -> bool;

  [[nodiscard]] auto peek(size_t offset = 0) const -> char;

  auto advance() -> char;

  void skip_whitespace();
  void skip_line_comment();

  auto lex_string() -> Token;
  auto lex_number() -> Token;
  auto lex_identifier() -> Token;
  auto lex_raw_block() -> Token;

  auto make_token(TokenType type, const std::string& lexeme) -> Token;

  auto make_invalid_token(const std::string& lexeme) -> Token;

  void emit_error(const std::string& message, SourceSpan span);

  void emit(Diagnostic diagnostic);

  void begin_token();

  [[nodiscard]] auto current_location() const -> SourceLocation;
  [[nodiscard]] auto current_span() const -> SourceSpan;

  static auto is_identifier_start(char c) -> bool;

  static auto is_identifier_character(char c) -> bool;

  static auto is_digit(char c) -> bool;

private:
  std::string m_source;

  size_t m_current = 0;

  size_t m_line   = 1;
  size_t m_column = 1;

  SourceLocation m_token_start;

  std::vector<Diagnostic> m_diagnostics;
};

} // namespace Melon
