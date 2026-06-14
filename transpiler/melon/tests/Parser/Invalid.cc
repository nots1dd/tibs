#include <catch2/catch_test_macros.hpp>

#include <Melon/Lexer/Lexer.hpp>

#include <Melon/Parser/Parser.hpp>

TEST_CASE("missing project name emits diagnostic")
{
  const std::string source =
    R"(
        project {

        }
        )";

  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();

  Melon::ASTContext context;

  Melon::Parser parser(context, std::move(tokens));

  parser.parse();

  REQUIRE_FALSE(parser.diagnostics().empty());
}

TEST_CASE("missing block emits diagnostic")
{
  const std::string source =
    R"(
        executable "app"
        )";

  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();

  Melon::ASTContext context;

  Melon::Parser parser(context, std::move(tokens));

  parser.parse();

  REQUIRE_FALSE(parser.diagnostics().empty());
}

TEST_CASE("unexpected token emits diagnostic")
{
  const std::string source =
    R"(
        @@@
        )";

  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();

  Melon::ASTContext context;

  Melon::Parser parser(context, std::move(tokens));

  parser.parse();

  REQUIRE_FALSE(parser.diagnostics().empty());
}

TEST_CASE("parser does not throw on overflowing integer literal")
{
  //
  // regression: stoll used to throw std::out_of_range on values exceeding
  // int64_t, crashing the process. The lexer now emits L005 and the parser
  // converts via from_chars, clamping invalid values to zero.
  //

  const std::string source =
    R"(
      project "app" {
        let huge = 99999999999999999999
      }
    )";

  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();

  Melon::ASTContext context;

  Melon::Parser parser(context, std::move(tokens));

  REQUIRE_NOTHROW(parser.parse());
}
