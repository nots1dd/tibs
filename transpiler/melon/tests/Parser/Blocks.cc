#include <catch2/catch_test_macros.hpp>

#include <Melon/Lexer/Lexer.hpp>
#include <Melon/Parser/Parser.hpp>

TEST_CASE("nested target blocks parse correctly")
{
  const std::string source =
    R"(
        project "engine" {

            executable "editor" {

            }

            static_library "core" {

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
