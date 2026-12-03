#pragma once

#include <string>

#include <Melon/Support/InternedString.hpp>
#include <Melon/AST/ASTVisitor.hpp>
#include <Melon/AST/StatementNode.hpp>
#include <Melon/AST/TargetType.hpp>

namespace Melon
{

struct TargetNode final : StatementNode
{
  TargetType type;

  InternedString name;

  StatementList statements;

  TargetNode() : StatementNode(ASTNodeKind::Target) {}

  void accept(ASTVisitor& visitor) override { visitor.visit_target(*this); }
};

} // namespace Melon
