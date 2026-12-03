#include <catch2/catch_test_macros.hpp>

#include <Melon/AST/ASTContext.hpp>
#include <Melon/AST/DeclarationNodes.hpp>
#include <Melon/AST/ProjectNode.hpp>
#include <Melon/Lexer/Lexer.hpp>
#include <Melon/Parser/Parser.hpp>

TEST_CASE("portable build directives parse")
{
  const std::string source = R"(
    project "app" {
      option enable_tests : bool = true "Enable tests"
      let build_mode = "Debug"
      message "configuring app"

      if enable_tests {
        message "tests enabled"
      } else {
        message "tests disabled"
      }
    }
  )";

  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();

  REQUIRE(lexer.diagnostics().empty());

  Melon::ASTContext context;
  Melon::Parser parser(context, std::move(tokens));

  auto unit = parser.parse();

  REQUIRE(parser.diagnostics().empty());

  auto* project = dynamic_cast<Melon::ProjectNode*>(unit.statements[0]);
  REQUIRE(project != nullptr);
  REQUIRE(project->statements.size() == 4);

  REQUIRE(dynamic_cast<Melon::OptionNode*>(project->statements[0]) != nullptr);
  REQUIRE(dynamic_cast<Melon::VariableNode*>(project->statements[1]) != nullptr);
  REQUIRE(dynamic_cast<Melon::MessageNode*>(project->statements[2]) != nullptr);

  auto* conditional = dynamic_cast<Melon::ConditionalNode*>(project->statements[3]);
  REQUIRE(conditional != nullptr);
  REQUIRE(conditional->then_statements.size() == 1);
  REQUIRE(conditional->else_statements.size() == 1);
}

