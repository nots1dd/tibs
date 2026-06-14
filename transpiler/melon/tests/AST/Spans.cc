#include <catch2/catch_test_macros.hpp>

#include <Melon/AST/ProjectNode.hpp>
#include <Melon/Lexer/Lexer.hpp>
#include <Melon/Parser/Parser.hpp>

TEST_CASE("project span covers full declaration")
{
  const std::string source =
    R"(
            project "demo" {
            }
        )";

  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();

  Melon::ASTContext context;

  Melon::Parser parser(context, std::move(tokens));

  auto unit = parser.parse();

  auto* project = dynamic_cast<Melon::ProjectNode*>(unit.statements[0]);

  REQUIRE(project != nullptr);
  REQUIRE(project->span.begin.line == 2);
  REQUIRE(project->span.end.line == 3);
}
