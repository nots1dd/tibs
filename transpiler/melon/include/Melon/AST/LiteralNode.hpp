#pragma once

#include <cstdint>
#include <string>
#include <variant>

#include <Melon/AST/ASTVisitor.hpp>
#include <Melon/AST/ExpressionNode.hpp>

namespace Melon
{

enum class LiteralType
{
  String,
  Integer,
  Boolean,
};

using LiteralValue = std::variant<std::string, int64_t, bool>;

struct LiteralNode final : ExpressionNode
{
  LiteralType  type;
  LiteralValue value;

  LiteralNode() : ExpressionNode(ASTNodeKind::Literal) {}

  void accept(ASTVisitor& visitor) override { visitor.visit_literal(*this); }
};

} // namespace Melon
