#pragma once

#include <Melon/AST/ArrayNode.hpp>
#include <Melon/AST/IdentifierNode.hpp>
#include <Melon/AST/LiteralNode.hpp>
#include <Melon/AST/QualifiedIdentifierNode.hpp>

#include <Melon/Sema/ResolvedType.hpp>

namespace Melon
{

class TypeResolver
{
public:
  [[nodiscard]]
  static auto resolve(ExpressionNode* expression) -> ResolvedType;

private:
  [[nodiscard]]
  static auto resolve_literal(LiteralNode* literal) -> ResolvedType;

  [[nodiscard]]
  static auto resolve_array(ArrayNode* array) -> ResolvedType;
};

} // namespace Melon
