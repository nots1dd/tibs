#include <catch2/catch_test_macros.hpp>

#include <Melon/AST/ProjectNode.hpp>
#include <Melon/AST/TargetNode.hpp>

#include <Melon/Lexer/Lexer.hpp>
#include <Melon/Parser/Parser.hpp>

TEST_CASE("target node parses correctly")
{
  const std::string source =
    R"(
            project "demo" {

                executable "app" {
                }
            }
        )";

  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();

  Melon::ASTContext context;

  Melon::Parser parser(context, std::move(tokens));

  auto unit = parser.parse();

  REQUIRE(parser.diagnostics().empty());

  auto* project = dynamic_cast<Melon::ProjectNode*>(unit.statements[0]);

  REQUIRE(project != nullptr);
  REQUIRE(project->statements.size() == 1);

  auto* target = dynamic_cast<Melon::TargetNode*>(project->statements[0]);

  REQUIRE(target != nullptr);
  REQUIRE(target->name.view() == "app");
  REQUIRE(target->type == Melon::TargetType::Executable);
}
