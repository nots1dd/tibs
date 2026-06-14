#pragma once

#include <Melon/AST/Visibility.hpp>
#include <Melon/AST/ASTVisitor.hpp>
#include <Melon/AST/ExpressionNode.hpp>
#include <Melon/AST/StatementNode.hpp>
#include <Melon/Support/InternedString.hpp>

namespace Melon
{

struct PropertyNode final : StatementNode
{
  InternedString name;

  Visibility visibility = Visibility::Default;

  ExpressionNode* value;

  PropertyNode() : StatementNode(ASTNodeKind::Property) {}

  void accept(ASTVisitor& visitor) override { visitor.visit_property(*this); }
};

} // namespace Melon
