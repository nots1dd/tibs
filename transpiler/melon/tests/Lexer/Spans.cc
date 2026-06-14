#include <catch2/catch_test_macros.hpp>

#include <Melon/Lexer/Lexer.hpp>

TEST_CASE("token spans are correct")
{
  const std::string source = "project";

  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();

  REQUIRE(tokens.size() >= 1);

  const auto& token = tokens[0];

  REQUIRE(token.type == Melon::TokenType::KeywordProject);
  REQUIRE(token.span.begin.line == 1);
  REQUIRE(token.span.begin.column == 1);
  REQUIRE(token.span.end.column == 8);
}
