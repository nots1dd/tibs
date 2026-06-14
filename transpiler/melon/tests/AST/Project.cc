#include <catch2/catch_test_macros.hpp>

#include <Melon/AST/ProjectNode.hpp>
#include <Melon/Lexer/Lexer.hpp>
#include <Melon/Parser/Parser.hpp>

TEST_CASE("project node parses correctly")
{
  const std::string source =
    R"(
            project "demo" {
            }
        )";

  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();

  REQUIRE(lexer.diagnostics().empty());

  Melon::ASTContext context;

  Melon::Parser parser(context, std::move(tokens));

  auto unit = parser.parse();

  REQUIRE(parser.diagnostics().empty());

  REQUIRE(unit.statements.size() == 1);

  auto* project = dynamic_cast<Melon::ProjectNode*>(unit.statements[0]);

  REQUIRE(project != nullptr);
  REQUIRE(project->name.view() == "demo");
}
