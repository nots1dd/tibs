#pragma once

#include <vector>

#include <Melon/AST/ExpressionNode.hpp>
#include <Melon/Sema/Symbol.hpp>
#include <Melon/Support/InternedString.hpp>
#include <Melon/AST/ASTVisitor.hpp>

namespace Melon
{

struct QualifiedIdentifierNode final : ExpressionNode
{
  std::vector<InternedString> parts;

  //
  // resolved semantic symbol
  //

  Symbol* symbol = nullptr;

  SymbolKind resolved_kind = SymbolKind::Project;

  ASTNode* resolved_declaration = nullptr;

  QualifiedIdentifierNode()

      : ExpressionNode(ASTNodeKind::QualifiedIdentifier)
  {
  }

  void accept(ASTVisitor& visitor) override { visitor.visit_qualified_identifier(*this); }
};

} // namespace Melon
