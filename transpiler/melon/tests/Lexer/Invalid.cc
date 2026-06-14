#include <catch2/catch_test_macros.hpp>

#include <Melon/Lexer/Lexer.hpp>

TEST_CASE("invalid characters emit diagnostics")
{
  const std::string source = "@";

  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();

  REQUIRE(tokens.size() == 2);

  REQUIRE(tokens[0].type == Melon::TokenType::Invalid);

  const auto& diagnostics = lexer.diagnostics();

  REQUIRE_FALSE(diagnostics.empty());

  const auto& diagnostic = diagnostics[0];

  //
  // top-level diagnostic
  //

  REQUIRE(diagnostic.code == Melon::DiagnosticCode::UnexpectedCharacter);
  REQUIRE(diagnostic.message == "unexpected character");

  //
  // labels
  //

  REQUIRE(diagnostic.labels.size() == 1);
  REQUIRE(diagnostic.labels[0].message == "unexpected character here");
}

TEST_CASE("integer literals overflowing int64_t emit L005")
{
  //
  // 20 nines comfortably overflows int64_t (max ≈ 9.22e18, 19 digits).
  //

  const std::string source = "99999999999999999999";

  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();

  //
  // the lexer still produces a Number token so downstream code recovers
  // cleanly; the diagnostic carries the failure.
  //

  REQUIRE(tokens.size() == 2);
  REQUIRE(tokens[0].type == Melon::TokenType::Number);

  const auto& diagnostics = lexer.diagnostics();

  REQUIRE(diagnostics.size() == 1);
  REQUIRE(diagnostics[0].code == Melon::DiagnosticCode::IntegerLiteralOutOfRange);
}

TEST_CASE("largest in-range integer literal lexes without diagnostic")
{
  //
  // 2^63 - 1 = 9223372036854775807, the maximum int64_t value.
  //

  const std::string source = "9223372036854775807";

  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();

  REQUIRE(tokens.size() == 2);
  REQUIRE(tokens[0].type == Melon::TokenType::Number);
  REQUIRE(lexer.diagnostics().empty());
}
