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

TEST_CASE("dot and plus lex as single tokens")
{
  const std::string source = "host.os + ";

  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();

  REQUIRE(tokens.size() == 5);

  REQUIRE(tokens[0].type == Melon::TokenType::Identifier);
  REQUIRE(tokens[1].type == Melon::TokenType::Dot);
  REQUIRE(tokens[2].type == Melon::TokenType::Identifier);
  REQUIRE(tokens[3].type == Melon::TokenType::Plus);
  REQUIRE(tokens[4].type == Melon::TokenType::EndOfFile);
}

TEST_CASE("colon lexes singly (v2 has no :: separator)")
{
  const std::string source = "option x : bool";

  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();

  REQUIRE(tokens.size() == 5);

  REQUIRE(tokens[0].type == Melon::TokenType::KeywordOption);
  REQUIRE(tokens[1].type == Melon::TokenType::Identifier);
  REQUIRE(tokens[2].type == Melon::TokenType::Colon);
  REQUIRE(tokens[3].type == Melon::TokenType::Identifier);
  REQUIRE(tokens[4].type == Melon::TokenType::EndOfFile);
}

TEST_CASE("tagged raw block preserves native syntax")
{
  const std::string source = R"(raw cmake {
    find_package(Threads REQUIRED)
    message(STATUS "${CMAKE_CXX_COMPILER_ID}")
  })";

  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();

  REQUIRE(lexer.diagnostics().empty());
  REQUIRE(tokens.size() == 4);
  REQUIRE(tokens[0].type == Melon::TokenType::KeywordRaw);
  REQUIRE(tokens[1].type == Melon::TokenType::Identifier);
  REQUIRE(tokens[1].lexeme == "cmake");
  REQUIRE(tokens[2].type == Melon::TokenType::RawBlock);
  REQUIRE(tokens[2].lexeme.find("find_package(Threads REQUIRED)") != std::string::npos);
  REQUIRE(tokens[2].lexeme.find("${CMAKE_CXX_COMPILER_ID}") != std::string::npos);
  REQUIRE(tokens[3].type == Melon::TokenType::EndOfFile);
}
