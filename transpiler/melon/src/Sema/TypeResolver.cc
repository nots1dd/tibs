#include <Melon/Sema/TypeResolver.hpp>

#include <Melon/AST/BinaryOpNode.hpp>
#include <Melon/AST/InterpolatedStringNode.hpp>
#include <Melon/AST/UnaryOpNode.hpp>

namespace Melon
{

auto TypeResolver::resolve(ExpressionNode* expression) -> ResolvedType
{
  if (!expression)
  {
    return {};
  }

  if (auto* literal = dynamic_cast<LiteralNode*>(expression))
  {
    return resolve_literal(literal);
  }

  //
  // an interpolated string is still semantically a string. The embedded names
  // are validated by BindingPass; here we only report the surface type so it
  // can pass property type-checks that expect String.
  //
  if (dynamic_cast<InterpolatedStringNode*>(expression))
  {
    return {.kind = SemanticType::String};
  }

  if (dynamic_cast<IdentifierNode*>(expression))
  {
    return {.kind = SemanticType::Identifier};
  }

  if (dynamic_cast<QualifiedIdentifierNode*>(expression))
  {
    return {.kind = SemanticType::Identifier};
  }

  if (auto* array = dynamic_cast<ArrayNode*>(expression))
  {
    return resolve_array(array);
  }

  //
  // every supported unary and binary operator yields a boolean: `not x`,
  // `a and b`, `a == b`, etc. resolved_type on the children is set by the
  // recursive resolve() calls in the visitor chain, not here, so we don't
  // need to recurse.
  //

  if (dynamic_cast<UnaryOpNode*>(expression))
  {
    return {.kind = SemanticType::Boolean};
  }

  if (dynamic_cast<BinaryOpNode*>(expression))
  {
    return {.kind = SemanticType::Boolean};
  }

  return {};
}

auto TypeResolver::resolve_literal(LiteralNode* literal) -> ResolvedType
{
  if (std::holds_alternative<std::string>(literal->value))
  {
    return {.kind = SemanticType::String};
  }

  if (std::holds_alternative<bool>(literal->value))
  {
    return {.kind = SemanticType::Boolean};
  }

  if (std::holds_alternative<int64_t>(literal->value))
  {
    return {.kind = SemanticType::Number};
  }

  return {};
}

auto TypeResolver::resolve_array(ArrayNode* array) -> ResolvedType
{
  if (array->elements.empty())
  {
    return {.kind = SemanticType::Array, .element_type = SemanticType::Invalid};
  }

  auto first = resolve(array->elements.front());

  SemanticType element_type = first.kind;

  //
  // homogeneous validation
  //

  for (size_t index = 1; index < array->elements.size(); ++index)
  {
    auto current = resolve(array->elements[index]);

    if (current.kind != element_type)
    {
      return {.kind = SemanticType::Invalid};
    }
  }

  return {.kind = SemanticType::Array, .element_type = element_type};
}

} // namespace Melon
