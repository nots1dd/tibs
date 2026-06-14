#include <catch2/catch_test_macros.hpp>

#include <Melon/Lexer/Lexer.hpp>

TEST_CASE("basic project lexing")
{
  const std::string source = R"(project "hello")";

  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();

  REQUIRE(tokens.size() == 3);
  REQUIRE(tokens[0].type == Melon::TokenType::KeywordProject);
  REQUIRE(tokens[1].type == Melon::TokenType::String);
  REQUIRE(tokens[2].type == Melon::TokenType::EndOfFile);
}
