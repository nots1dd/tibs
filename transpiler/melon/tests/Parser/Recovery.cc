#include <catch2/catch_test_macros.hpp>

#include <Melon/Lexer/Lexer.hpp>
#include <Melon/Parser/Parser.hpp>

TEST_CASE("parser recovers after invalid top-level tokens")
{
  const std::string source =
    R"(
        @@@

        project "valid" {

        }
        )";

  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();

  Melon::ASTContext context;

  Melon::Parser parser(context, std::move(tokens));

  auto unit = parser.parse();

  REQUIRE_FALSE(parser.diagnostics().empty());
  REQUIRE(unit.statements.size() == 1);
}

TEST_CASE("parser recovers inside project block")
{
  const std::string source =
    R"(
        project "engine" {

            @@@

            executable "editor" {

            }
        }
        )";

  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();

  Melon::ASTContext context;

  Melon::Parser parser(context, std::move(tokens));

  auto unit = parser.parse();

  REQUIRE_FALSE(parser.diagnostics().empty());
  REQUIRE(unit.statements.size() == 1);
}

TEST_CASE("multiple invalid tokens do not infinite loop")
{
  const std::string source = "@@@@@@@@@@@@@@@@@@@@@@@";

  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();

  Melon::ASTContext context;

  Melon::Parser parser(context, std::move(tokens));

  REQUIRE_NOTHROW(parser.parse());
}

TEST_CASE("parser continues after malformed declaration")
{
  const std::string source =
    R"(
        executable {

        }

        project "good" {

        }
        )";

  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();

  Melon::ASTContext context;

  Melon::Parser parser(context, std::move(tokens));

  auto unit = parser.parse();

  REQUIRE_FALSE(parser.diagnostics().empty());
  REQUIRE(unit.statements.size() >= 1);
}
