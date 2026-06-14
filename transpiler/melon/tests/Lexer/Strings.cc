#include <catch2/catch_test_macros.hpp>

#include <Melon/Lexer/Lexer.hpp>

TEST_CASE("escaped strings lex correctly")
{
  const std::string source = R"("hello\nworld\t\"test\"")";

  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();

  REQUIRE(tokens.size() == 2);
  REQUIRE(tokens[0].type == Melon::TokenType::String);
  REQUIRE(tokens[0].lexeme == "hello\nworld\t\"test\"");
}

TEST_CASE("unterminated string emits diagnostic")
{
  const std::string source = R"("unterminated)";

  Melon::Lexer lexer(source);

  lexer.tokenize();

  const auto& diagnostics = lexer.diagnostics();

  REQUIRE_FALSE(diagnostics.empty());
  REQUIRE(diagnostics[0].message == "unterminated string literal");
}
