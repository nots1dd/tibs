#pragma once

#include <Melon/Sema/ResolvedType.hpp>
#include <Melon/AST/ASTNode.hpp>

namespace Melon
{

struct ExpressionNode : ASTNode
{
  explicit ExpressionNode(ASTNodeKind nodeKind) : ASTNode(nodeKind) {}

  ResolvedType resolved_type;

  ~ExpressionNode() override = default;
};

} // namespace Melon
