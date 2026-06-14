#pragma once

#include <string>

#include <Melon/Support/InternedString.hpp>
#include <Melon/AST/ASTVisitor.hpp>
#include <Melon/AST/StatementNode.hpp>
#include <Melon/AST/TargetType.hpp>

namespace Melon
{

struct Symbol;

struct TargetNode final : StatementNode
{
  TargetType type;

  InternedString name;

  std::string qualified_name;

  Symbol* symbol = nullptr;

  StatementList statements;

  TargetNode() : StatementNode(ASTNodeKind::Target) {}

  void accept(ASTVisitor& visitor) override { visitor.visit_target(*this); }
};

} // namespace Melon
