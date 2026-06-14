#pragma once

#include <Melon/AST/ASTVisitor.hpp>
#include <Melon/Support/InternedString.hpp>
#include <Melon/AST/StatementNode.hpp>

namespace Melon
{

struct Symbol;

struct NamespaceNode final : StatementNode
{
  InternedString name;

  Symbol* symbol = nullptr;

  StatementList statements;

  NamespaceNode()
      : StatementNode(ASTNodeKind::Namespace)
  {
  }

  void accept(ASTVisitor& visitor) override { visitor.visit_namespace(*this); }
};

} // namespace Melon
