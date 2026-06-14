#include <catch2/catch_test_macros.hpp>

#include <Melon/Lexer/Lexer.hpp>

TEST_CASE("hash comments are skipped")
{
  const std::string source =
    R"(
        # this is a comment
        project "hello"
        )";

  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();

  REQUIRE(tokens.size() == 3);
  REQUIRE(tokens[0].type == Melon::TokenType::KeywordProject);
}

TEST_CASE("slash comments are skipped")
{
  const std::string source =
    R"(
        // comment
        executable "app"
        )";

  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();

  REQUIRE(tokens.size() == 3);
  REQUIRE(tokens[0].type == Melon::TokenType::KeywordExecutable);
}
