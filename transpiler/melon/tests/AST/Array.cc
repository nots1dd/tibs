#include <catch2/catch_test_macros.hpp>

#include <Melon/AST/ArrayNode.hpp>
#include <Melon/AST/LiteralNode.hpp>
#include <Melon/AST/PropertyNode.hpp>
#include <Melon/AST/TargetNode.hpp>

#include <Melon/Lexer/Lexer.hpp>

#include <Melon/Parser/Parser.hpp>

TEST_CASE("array parses correctly")
{
  const std::string source =
    R"(
            executable "app" {

                sources [
                    "main.cpp",
                    "util.cpp"
                ]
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

  auto* property = dynamic_cast<Melon::PropertyNode*>(target->statements[0]);

  REQUIRE(property != nullptr);

  auto* array = dynamic_cast<Melon::ArrayNode*>(property->value);

  REQUIRE(array != nullptr);
  REQUIRE(array->elements.size() == 2);
}
