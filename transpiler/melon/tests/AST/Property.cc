#include <catch2/catch_test_macros.hpp>

#include <Melon/AST/LiteralNode.hpp>
#include <Melon/AST/PropertyNode.hpp>
#include <Melon/AST/TargetNode.hpp>

#include <Melon/AST/LiteralUtils.hpp>
#include <Melon/Lexer/Lexer.hpp>
#include <Melon/Parser/Parser.hpp>

TEST_CASE("property literal parses correctly")
{
  const std::string source =
    R"(
            executable "app" {

                cpp_standard 23
            }
        )";

  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();

  Melon::ASTContext context;

  Melon::Parser parser(context, std::move(tokens));

  auto unit = parser.parse();

  REQUIRE(parser.diagnostics().empty());

  auto* target = dynamic_cast<Melon::TargetNode*>(unit.statements[0]);

  REQUIRE(target != nullptr);
  REQUIRE(target->statements.size() == 1);

  auto* property = dynamic_cast<Melon::PropertyNode*>(target->statements[0]);

  REQUIRE(property != nullptr);
  REQUIRE(property->name.view() == "cpp_standard");

  auto* literal = dynamic_cast<Melon::LiteralNode*>(property->value);

  REQUIRE(literal != nullptr);
  REQUIRE(literal_is_integer(*literal));
  REQUIRE(literal_as_integer(*literal) == 23);
}
