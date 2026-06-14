#pragma once


#include <Melon/AST/ASTVisitor.hpp>
#include <Melon/AST/ExpressionNode.hpp>

namespace Melon
{

struct ArrayNode final : ExpressionNode
{
  NodeList<ExpressionNode> elements;

  ArrayNode() : ExpressionNode(ASTNodeKind::Array) {}

  void accept(ASTVisitor& visitor) override { visitor.visit_array(*this); }
};

} // namespace Melon
