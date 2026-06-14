#include <catch2/catch_test_macros.hpp>

#include <Melon/Lexer/Lexer.hpp>

TEST_CASE("large identifier lexes correctly")
{
  std::string source(100000, 'a');

  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();

  REQUIRE(tokens.size() == 2);
  REQUIRE(tokens[0].type == Melon::TokenType::Identifier);
  REQUIRE(tokens[0].lexeme.size() == 100000);
}

TEST_CASE("large string lexes correctly")
{
  std::string source = "\"" + std::string(100000, 'x') + "\"";

  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();

  REQUIRE(tokens.size() == 2);
  REQUIRE(tokens[0].type == Melon::TokenType::String);
}

TEST_CASE("many nested punctuations lex correctly")
{
  std::string source;

  for (int i = 0; i < 10000; ++i)
  {
    source += "{[(())]}";
  }

  Melon::Lexer lexer(source);

  REQUIRE_NOTHROW(lexer.tokenize());
}

TEST_CASE("many invalid characters emit diagnostics")
{
  std::string source(1000, '@');

  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();

  REQUIRE(lexer.diagnostics().size() == 1000);
  REQUIRE(tokens.size() == 1001);
}
