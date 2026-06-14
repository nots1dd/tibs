#include <catch2/catch_test_macros.hpp>

#include <Melon/Lexer/Lexer.hpp>
#include <Melon/Parser/Parser.hpp>

TEST_CASE("nested targets parse correctly")
{
  const std::string source =
    R"(
        project "engine" {

            executable "editor" {

                static_library "nested" {

                }
            }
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

TEST_CASE("deep nesting does not crash parser")
{
  std::string source;

  for (int i = 0; i < 100; ++i)
  {
    source += "project \"x\" {";
  }

  for (int i = 0; i < 100; ++i)
  {
    source += "}";
  }

  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();

  Melon::ASTContext context;

  Melon::Parser parser(context, std::move(tokens));

  REQUIRE_NOTHROW(parser.parse());
}
