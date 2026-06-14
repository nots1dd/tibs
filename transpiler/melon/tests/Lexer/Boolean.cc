#include <catch2/catch_test_macros.hpp>

#include <Melon/Lexer/Lexer.hpp>

TEST_CASE("true keyword lexes correctly")
{
  const std::string source = "true";

  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();

  REQUIRE(tokens.size() == 2);
  REQUIRE(tokens[0].type == Melon::TokenType::KeywordTrue);
  REQUIRE(tokens[0].lexeme == "true");
}

TEST_CASE("false keyword lexes correctly")
{
  const std::string source = "false";

  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();

  REQUIRE(tokens.size() == 2);
  REQUIRE(tokens[0].type == Melon::TokenType::KeywordFalse);
  REQUIRE(tokens[0].lexeme == "false");
}

TEST_CASE("boolean keywords inside properties lex correctly")
{
  const std::string source =
    R"(
            unity_build true
            warnings false
        )";

  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();

  REQUIRE(tokens.size() >= 4);

  REQUIRE(tokens[0].type == Melon::TokenType::Identifier);
  REQUIRE(tokens[1].type == Melon::TokenType::KeywordTrue);
  REQUIRE(tokens[2].type == Melon::TokenType::Identifier);
  REQUIRE(tokens[3].type == Melon::TokenType::KeywordFalse);
}
