#pragma once

#include <Melon/AST/ExpressionNode.hpp>
#include <Melon/Sema/Symbol.hpp>
#include <Melon/Support/InternedString.hpp>

namespace Melon
{

struct IdentifierNode final : ExpressionNode
{
  IdentifierNode() : ExpressionNode(ASTNodeKind::Identifier) {}

  InternedString name;

  //
  // semantic binding
  //

  Symbol* symbol = nullptr;

  SymbolKind resolved_kind = SymbolKind::Project;

  ASTNode* resolved_declaration = nullptr;

  auto accept(ASTVisitor& visitor) -> void override;
};

} // namespace Melon
