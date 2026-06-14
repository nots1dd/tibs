#include <catch2/catch_test_macros.hpp>

#include <Melon/Lexer/Lexer.hpp>

TEST_CASE("nested punctuation lexes correctly")
{
  const std::string source = "{ [ ( ) ] }";

  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();

  REQUIRE(tokens.size() == 7);

  REQUIRE(tokens[0].type == Melon::TokenType::LBrace);
  REQUIRE(tokens[1].type == Melon::TokenType::LBracket);
  REQUIRE(tokens[2].type == Melon::TokenType::LParen);
  REQUIRE(tokens[3].type == Melon::TokenType::RParen);
  REQUIRE(tokens[4].type == Melon::TokenType::RBracket);
  REQUIRE(tokens[5].type == Melon::TokenType::RBrace);
  REQUIRE(tokens[6].type == Melon::TokenType::EndOfFile);
}

TEST_CASE("qualified separator lexes as one token")
{
  const std::string source = "core::lexer";

  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();

  REQUIRE(tokens.size() == 4);

  REQUIRE(tokens[0].type == Melon::TokenType::Identifier);
  REQUIRE(tokens[1].type == Melon::TokenType::ColonColon);
  REQUIRE(tokens[2].type == Melon::TokenType::Identifier);
  REQUIRE(tokens[3].type == Melon::TokenType::EndOfFile);
}

TEST_CASE("raw block preserves native syntax")
{
  const std::string source = R"(raw {
    find_package(Threads REQUIRED)
    message(STATUS "${CMAKE_CXX_COMPILER_ID}")
  })";

  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();

  REQUIRE(lexer.diagnostics().empty());
  REQUIRE(tokens.size() == 3);
  REQUIRE(tokens[0].type == Melon::TokenType::KeywordRaw);
  REQUIRE(tokens[1].type == Melon::TokenType::RawBlock);
  REQUIRE(tokens[1].lexeme.find("find_package(Threads REQUIRED)") != std::string::npos);
  REQUIRE(tokens[1].lexeme.find("${CMAKE_CXX_COMPILER_ID}") != std::string::npos);
  REQUIRE(tokens[2].type == Melon::TokenType::EndOfFile);
}
