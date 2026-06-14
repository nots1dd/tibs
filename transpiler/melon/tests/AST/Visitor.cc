#include <catch2/catch_test_macros.hpp>

#include <Melon/AST/ASTVisitor.hpp>
#include <Melon/AST/ProjectNode.hpp>
#include <Melon/Lexer/Lexer.hpp>
#include <Melon/Parser/Parser.hpp>

class CountingVisitor : public Melon::ASTVisitor
{
public:
  int projects = 0;

  int targets = 0;

  int properties = 0;

  int literals = 0;

  int arrays = 0;

  void visit_project(Melon::ProjectNode&) override { ++projects; }

  void visit_target(Melon::TargetNode&) override { ++targets; }

  void visit_property(Melon::PropertyNode&) override { ++properties; }

  void visit_literal(Melon::LiteralNode&) override { ++literals; }

  void visit_array(Melon::ArrayNode&) override { ++arrays; }
};

TEST_CASE("visitor dispatch works")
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

  CountingVisitor visitor;

  unit.statements[0]->accept(visitor);

  REQUIRE(visitor.projects == 1);
}
