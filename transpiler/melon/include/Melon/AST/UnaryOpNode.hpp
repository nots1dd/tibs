#pragma once

#include <Melon/AST/ASTVisitor.hpp>
#include <Melon/AST/ExpressionNode.hpp>

namespace Melon
{

//
// unary operators that appear in conditional expressions. Kept intentionally
// small - this is a build DSL, not a general-purpose expression language.
// Symbolic and word forms (`!x` / `not x`) lex to the same token, so they
// share a single enum value here.
//
enum class UnaryOperator
{
  Not,
};

struct UnaryOpNode final : ExpressionNode
{
  UnaryOperator   op;

  ExpressionNode* operand = nullptr;

  UnaryOpNode() : ExpressionNode(ASTNodeKind::UnaryOp) {}

  void accept(ASTVisitor& visitor) override { visitor.visit_unary_op(*this); }
};

[[nodiscard]]
auto unary_operator_name(UnaryOperator op) -> const char*;

} // namespace Melon
