#include <catch2/catch_test_macros.hpp>

#include <Melon/AST/LiteralNode.hpp>
#include <Melon/AST/LiteralUtils.hpp>

#include <Melon/AST/PropertyNode.hpp>
#include <Melon/Lexer/Lexer.hpp>
#include <Melon/Parser/Parser.hpp>

TEST_CASE("boolean literal stores typed value")
{
  const std::string source =
    R"(
            unity_build true
        )";

  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();
  Melon::ASTContext context;

  Melon::Parser parser(context, std::move(tokens));

  auto unit = parser.parse();

  REQUIRE(parser.diagnostics().empty());

  auto* property = dynamic_cast<Melon::PropertyNode*>(unit.statements[0]);

  REQUIRE(property != nullptr);

  auto* literal = dynamic_cast<Melon::LiteralNode*>(property->value);

  REQUIRE(literal != nullptr);

  REQUIRE(literal_is_boolean(*literal));

  REQUIRE(literal_as_boolean(*literal));
}
