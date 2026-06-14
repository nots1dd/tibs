#include <catch2/catch_test_macros.hpp>

#include <Melon/AST/ExpressionNode.hpp>
#include <Melon/AST/LiteralNode.hpp>
#include <Melon/Lexer/Lexer.hpp>
#include <Melon/Parser/Parser.hpp>

TEST_CASE("true parses as boolean literal")
{
  const std::string source =
    R"(
            unity_build true
        )";

  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();

  REQUIRE(lexer.diagnostics().empty());

  Melon::ASTContext context;

  Melon::Parser parser(context, std::move(tokens));

  auto unit = parser.parse();

  REQUIRE(parser.diagnostics().empty());
  REQUIRE(unit.statements.size() == 1);

  auto* property = dynamic_cast<Melon::PropertyNode*>(unit.statements[0]);

  REQUIRE(property != nullptr);

  auto* literal = dynamic_cast<Melon::LiteralNode*>(property->value);

  REQUIRE(literal != nullptr);
  REQUIRE(literal->type == Melon::LiteralType::Boolean);
  REQUIRE(std::get<bool>(literal->value) == true);
}

TEST_CASE("false parses as boolean literal")
{
  const std::string source =
    R"(
            warnings false
        )";

  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();

  REQUIRE(lexer.diagnostics().empty());

  Melon::ASTContext context;

  Melon::Parser parser(context, std::move(tokens));

  auto unit = parser.parse();

  REQUIRE(parser.diagnostics().empty());
  REQUIRE(unit.statements.size() == 1);

  auto* property = dynamic_cast<Melon::PropertyNode*>(unit.statements[0]);

  REQUIRE(property != nullptr);

  auto* literal = dynamic_cast<Melon::LiteralNode*>(property->value);

  REQUIRE(literal != nullptr);
  REQUIRE(literal->type == Melon::LiteralType::Boolean);
  REQUIRE(std::get<bool>(literal->value) == false);
}

TEST_CASE("boolean properties parse inside target")
{
  const std::string source =
    R"(
            executable "app" {

                unity_build true

                warnings false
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
}
