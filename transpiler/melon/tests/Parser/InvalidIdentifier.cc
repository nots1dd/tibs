#include <catch2/catch_test_macros.hpp>

#include <Melon/AST/ASTContext.hpp>
#include <Melon/AST/IdentifierNode.hpp>
#include <Melon/AST/PropertyNode.hpp>
#include <Melon/AST/TargetNode.hpp>

#include <Melon/Lexer/Lexer.hpp>
#include <Melon/Parser/Parser.hpp>

TEST_CASE("identifier expressions parse")
{
  const std::string source =
    R"(
      executable "app" {
        deps __internal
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

  auto* target = dynamic_cast<Melon::TargetNode*>(unit.statements[0]);

  REQUIRE(target != nullptr);
  REQUIRE(target->statements.size() == 1);

  auto* property = dynamic_cast<Melon::PropertyNode*>(target->statements[0]);

  REQUIRE(property != nullptr);

  auto* identifier = dynamic_cast<Melon::IdentifierNode*>(property->value);

  REQUIRE(identifier != nullptr);
  REQUIRE(identifier->name.view() == "__internal");
}
