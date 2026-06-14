#include <catch2/catch_test_macros.hpp>

#include <Melon/Lexer/Lexer.hpp>

TEST_CASE("escaped quote lexes correctly")
{
  const std::string source = R"("hello\"world")";

  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();

  REQUIRE(tokens.size() == 2);
  REQUIRE(tokens[0].type == Melon::TokenType::String);
  REQUIRE(tokens[0].lexeme == "hello\"world");
}

TEST_CASE("escaped backslash lexes correctly")
{
  const std::string source = R"("path\\to\\file")";

  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();

  REQUIRE(tokens[0].lexeme == "path\\to\\file");
}

TEST_CASE("invalid escape sequence does not crash")
{
  const std::string source = R"("\q")";

  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();

  REQUIRE(tokens.size() == 2);

  REQUIRE(tokens[0].type == Melon::TokenType::String);
}

TEST_CASE("multiple escape sequences lex correctly")
{
  const std::string source = R"("a\nb\tc\\d\"e")";

  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();

  REQUIRE(tokens[0].lexeme == "a\nb\tc\\d\"e");
}
