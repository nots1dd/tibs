#pragma once

#include <Melon/Support/InternedString.hpp>
#include <Melon/AST/ASTVisitor.hpp>
#include <Melon/AST/StatementNode.hpp>

namespace Melon
{

struct ProjectNode final : StatementNode
{
  InternedString name;

  StatementList statements;

  ProjectNode() : StatementNode(ASTNodeKind::Project) {}

  void accept(ASTVisitor& visitor) override { visitor.visit_project(*this); }
};

} // namespace Melon
