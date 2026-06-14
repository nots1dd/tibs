#include <catch2/catch_test_macros.hpp>

#include <Melon/Lexer/Lexer.hpp>

#include <Melon/Parser/Parser.hpp>

TEST_CASE("parse simple project")
{
  const std::string source =
    R"(
        project "hello" {

        }
        )";

  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();

  Melon::ASTContext context;

  Melon::Parser parser(context, std::move(tokens));

  auto unit = parser.parse();

  REQUIRE(parser.diagnostics().empty());
  REQUIRE(unit.statements.size() == 1);
}

TEST_CASE("parse executable target")
{
  const std::string source =
    R"(
        executable "app" {

        }
        )";

  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();

  Melon::ASTContext context;

  Melon::Parser parser(context, std::move(tokens));

  auto unit = parser.parse();

  REQUIRE(parser.diagnostics().empty());
  REQUIRE(unit.statements.size() == 1);
}
