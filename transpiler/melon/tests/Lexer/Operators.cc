#include <catch2/catch_test_macros.hpp>

#include <Melon/Lexer/Lexer.hpp>

namespace
{

auto lex(const std::string& source) -> std::vector<Melon::Token>
{
  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();

  REQUIRE(lexer.diagnostics().empty());

  return tokens;
}

} // namespace

TEST_CASE("lexer recognises comparison operators")
{
  auto tokens = lex("== != < > <= >=");

  REQUIRE(tokens.size() >= 6);
  REQUIRE(tokens[0].type == Melon::TokenType::EqualEqual);
  REQUIRE(tokens[1].type == Melon::TokenType::BangEqual);
  REQUIRE(tokens[2].type == Melon::TokenType::Less);
  REQUIRE(tokens[3].type == Melon::TokenType::Greater);
  REQUIRE(tokens[4].type == Melon::TokenType::LessEqual);
  REQUIRE(tokens[5].type == Melon::TokenType::GreaterEqual);
}

TEST_CASE("lexer recognises logical operators")
{
  auto tokens = lex("&& || ! and or not");

  REQUIRE(tokens.size() >= 6);
  REQUIRE(tokens[0].type == Melon::TokenType::AmpAmp);
  REQUIRE(tokens[1].type == Melon::TokenType::PipePipe);
  REQUIRE(tokens[2].type == Melon::TokenType::Bang);
  REQUIRE(tokens[3].type == Melon::TokenType::KeywordAnd);
  REQUIRE(tokens[4].type == Melon::TokenType::KeywordOr);
  REQUIRE(tokens[5].type == Melon::TokenType::KeywordNot);
}

TEST_CASE("lexer keeps single = distinct from ==")
{
  auto tokens = lex("= ==");

  REQUIRE(tokens.size() >= 2);
  REQUIRE(tokens[0].type == Melon::TokenType::Equal);
  REQUIRE(tokens[1].type == Melon::TokenType::EqualEqual);
}

TEST_CASE("lexer rejects stray ampersand and pipe")
{
  Melon::Lexer lexer("& |");

  auto tokens = lexer.tokenize();

  REQUIRE(lexer.diagnostics().size() == 2);
}
