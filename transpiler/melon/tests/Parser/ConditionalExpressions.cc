#include <catch2/catch_test_macros.hpp>

#include <Melon/AST/ASTContext.hpp>
#include <Melon/AST/BinaryOpNode.hpp>
#include <Melon/AST/BuildDirectiveNodes.hpp>
#include <Melon/AST/IdentifierNode.hpp>
#include <Melon/AST/LiteralNode.hpp>
#include <Melon/AST/ProjectNode.hpp>
#include <Melon/AST/UnaryOpNode.hpp>
#include <Melon/Lexer/Lexer.hpp>
#include <Melon/Parser/Parser.hpp>

namespace
{

auto extract_condition(const Melon::TranslationUnit& unit) -> Melon::ExpressionNode*
{
  auto* project = dynamic_cast<Melon::ProjectNode*>(unit.statements[0]);
  REQUIRE(project != nullptr);
  REQUIRE_FALSE(project->statements.empty());

  auto* conditional = dynamic_cast<Melon::ConditionalNode*>(project->statements[0]);
  REQUIRE(conditional != nullptr);

  return conditional->condition;
}

} // namespace

TEST_CASE("if condition supports symbolic logical operators")
{
  const std::string source = R"(
    project "app" {
      if a && b || c {
        message "ok"
      }
    }
  )";

  Melon::Lexer lexer(source);
  auto         tokens = lexer.tokenize();
  REQUIRE(lexer.diagnostics().empty());

  Melon::ASTContext context;
  Melon::Parser     parser(context, std::move(tokens));
  auto              unit = parser.parse();
  REQUIRE(parser.diagnostics().empty());

  auto* condition = extract_condition(unit);

  //
  // expected tree: ((a && b) || c) -- OR is lowest binding, so `a && b` is
  // the left child of OR
  //

  auto* outer = dynamic_cast<Melon::BinaryOpNode*>(condition);
  REQUIRE(outer != nullptr);
  REQUIRE(outer->op == Melon::BinaryOperator::LogicalOr);

  auto* left_and = dynamic_cast<Melon::BinaryOpNode*>(outer->left);
  REQUIRE(left_and != nullptr);
  REQUIRE(left_and->op == Melon::BinaryOperator::LogicalAnd);
}

TEST_CASE("if condition supports keyword logical operators")
{
  const std::string source = R"(
    project "app" {
      if a and b or c {
        message "ok"
      }
    }
  )";

  Melon::Lexer lexer(source);
  auto         tokens = lexer.tokenize();
  REQUIRE(lexer.diagnostics().empty());

  Melon::ASTContext context;
  Melon::Parser     parser(context, std::move(tokens));
  auto              unit = parser.parse();
  REQUIRE(parser.diagnostics().empty());

  auto* outer = dynamic_cast<Melon::BinaryOpNode*>(extract_condition(unit));
  REQUIRE(outer != nullptr);
  REQUIRE(outer->op == Melon::BinaryOperator::LogicalOr);
}

TEST_CASE("comparison binds tighter than logical AND")
{
  const std::string source = R"(
    project "app" {
      if a == 1 and b != 2 {
        message "ok"
      }
    }
  )";

  Melon::Lexer lexer(source);
  auto         tokens = lexer.tokenize();
  REQUIRE(lexer.diagnostics().empty());

  Melon::ASTContext context;
  Melon::Parser     parser(context, std::move(tokens));
  auto              unit = parser.parse();
  REQUIRE(parser.diagnostics().empty());

  auto* outer = dynamic_cast<Melon::BinaryOpNode*>(extract_condition(unit));
  REQUIRE(outer != nullptr);
  REQUIRE(outer->op == Melon::BinaryOperator::LogicalAnd);

  auto* left = dynamic_cast<Melon::BinaryOpNode*>(outer->left);
  REQUIRE(left != nullptr);
  REQUIRE(left->op == Melon::BinaryOperator::Equal);

  auto* right = dynamic_cast<Melon::BinaryOpNode*>(outer->right);
  REQUIRE(right != nullptr);
  REQUIRE(right->op == Melon::BinaryOperator::NotEqual);
}

TEST_CASE("unary not binds tighter than AND")
{
  const std::string source = R"(
    project "app" {
      if not a and b {
        message "ok"
      }
    }
  )";

  Melon::Lexer lexer(source);
  auto         tokens = lexer.tokenize();
  REQUIRE(lexer.diagnostics().empty());

  Melon::ASTContext context;
  Melon::Parser     parser(context, std::move(tokens));
  auto              unit = parser.parse();
  REQUIRE(parser.diagnostics().empty());

  auto* outer = dynamic_cast<Melon::BinaryOpNode*>(extract_condition(unit));
  REQUIRE(outer != nullptr);
  REQUIRE(outer->op == Melon::BinaryOperator::LogicalAnd);

  auto* left = dynamic_cast<Melon::UnaryOpNode*>(outer->left);
  REQUIRE(left != nullptr);
  REQUIRE(left->op == Melon::UnaryOperator::Not);
}

TEST_CASE("parentheses override operator precedence")
{
  const std::string source = R"(
    project "app" {
      if (a or b) and c {
        message "ok"
      }
    }
  )";

  Melon::Lexer lexer(source);
  auto         tokens = lexer.tokenize();
  REQUIRE(lexer.diagnostics().empty());

  Melon::ASTContext context;
  Melon::Parser     parser(context, std::move(tokens));
  auto              unit = parser.parse();
  REQUIRE(parser.diagnostics().empty());

  auto* outer = dynamic_cast<Melon::BinaryOpNode*>(extract_condition(unit));
  REQUIRE(outer != nullptr);
  REQUIRE(outer->op == Melon::BinaryOperator::LogicalAnd);

  //
  // left child should be the OR sub-expression - without parens precedence
  // would have placed AND inside OR instead.
  //

  auto* left = dynamic_cast<Melon::BinaryOpNode*>(outer->left);
  REQUIRE(left != nullptr);
  REQUIRE(left->op == Melon::BinaryOperator::LogicalOr);
}

TEST_CASE("relational operators parse and bind tighter than equality")
{
  const std::string source = R"(
    project "app" {
      if a < b == c {
        message "ok"
      }
    }
  )";

  Melon::Lexer lexer(source);
  auto         tokens = lexer.tokenize();
  REQUIRE(lexer.diagnostics().empty());

  Melon::ASTContext context;
  Melon::Parser     parser(context, std::move(tokens));
  auto              unit = parser.parse();
  REQUIRE(parser.diagnostics().empty());

  auto* outer = dynamic_cast<Melon::BinaryOpNode*>(extract_condition(unit));
  REQUIRE(outer != nullptr);
  REQUIRE(outer->op == Melon::BinaryOperator::Equal);

  auto* left = dynamic_cast<Melon::BinaryOpNode*>(outer->left);
  REQUIRE(left != nullptr);
  REQUIRE(left->op == Melon::BinaryOperator::Less);
}
