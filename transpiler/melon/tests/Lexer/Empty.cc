#include <catch2/catch_test_macros.hpp>

#include <Melon/Lexer/Lexer.hpp>

TEST_CASE("empty file produces eof token")
{
  const std::string source = "";

  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();

  REQUIRE(tokens.size() == 1);
  REQUIRE(tokens[0].type == Melon::TokenType::EndOfFile);
}

TEST_CASE("whitespace only file produces eof token")
{

  const std::string source = "   \n\t\r\n   ";

  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();

  REQUIRE(tokens.size() == 1);
  REQUIRE(tokens[0].type == Melon::TokenType::EndOfFile);
}
