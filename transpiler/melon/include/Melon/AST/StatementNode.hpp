#pragma once

#include <Melon/AST/ASTNode.hpp>
#include <vector>

namespace Melon
{

struct StatementNode : ASTNode
{
  explicit StatementNode(ASTNodeKind nodeKind) : ASTNode(nodeKind) {}

  ~StatementNode() override = default;
};

using StatementList = std::vector<StatementNode*>;

} // namespace Melon
