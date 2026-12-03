#pragma once

#include <Melon/AST/ArrayNode.hpp>
#include <Melon/AST/IdentifierNode.hpp>
#include <Melon/AST/LiteralNode.hpp>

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
  static auto resolve_array(ArrayNode* array, unsigned depth) -> ResolvedType;

  [[nodiscard]]
  static auto resolve_identifier(IdentifierNode* identifier, unsigned depth) -> ResolvedType;

  static constexpr unsigned k_max_resolution_depth = 16;
};

} // namespace Melon
