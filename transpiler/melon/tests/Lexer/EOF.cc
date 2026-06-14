#include <catch2/catch_test_macros.hpp>

#include <Melon/Lexer/Lexer.hpp>

TEST_CASE("unterminated escape at eof emits diagnostic")
{
  const std::string source = "\"hello\\";

  Melon::Lexer lexer(source);

  lexer.tokenize();

  const auto& diagnostics = lexer.diagnostics();

  REQUIRE_FALSE(diagnostics.empty());
}

TEST_CASE("unterminated string at eof emits diagnostic")
{
  const std::string source = "\"hello";

  Melon::Lexer lexer(source);

  lexer.tokenize();

  const auto& diagnostics = lexer.diagnostics();

  REQUIRE_FALSE(diagnostics.empty());
  REQUIRE(diagnostics[0].message == "unterminated string literal");
}

TEST_CASE("comment at eof lexes correctly")
{
  const std::string source = "// comment";

  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();

  REQUIRE(tokens.size() == 1);
  REQUIRE(tokens[0].type == Melon::TokenType::EndOfFile);
}
