#pragma once

#include <Melon/AST/ASTVisitor.hpp>
#include <Melon/AST/ExpressionNode.hpp>

namespace Melon
{

//
// binary operators in order from highest to lowest precedence within their
// family. Comparison ops sit above logical ops so `a == b and c == d` parses
// as `(a == b) and (c == d)`. The DSL-side spelling (symbolic vs keyword)
// collapses to a single enum value - both forms render identically in the
// generated CMake.
//
enum class BinaryOperator
{
  Less,
  Greater,
  LessEqual,
  GreaterEqual,
  Equal,
  NotEqual,
  LogicalAnd,
  LogicalOr,

  //
  // `a + b` — transpile-time concatenation of two arrays (same element type)
  // or two strings. Evaluated by the configure step; never reaches a backend.
  //
  Concat,
};

struct BinaryOpNode final : ExpressionNode
{
  BinaryOperator  op;

  ExpressionNode* left  = nullptr;

  ExpressionNode* right = nullptr;

  BinaryOpNode() : ExpressionNode(ASTNodeKind::BinaryOp) {}

  void accept(ASTVisitor& visitor) override { visitor.visit_binary_op(*this); }
};

[[nodiscard]]
auto binary_operator_name(BinaryOperator op) -> const char*;

} // namespace Melon
