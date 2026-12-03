#include <Melon/Sema/TypeResolver.hpp>

#include <Melon/AST/AttributeNode.hpp>
#include <Melon/AST/BinaryOpNode.hpp>
#include <Melon/AST/DeclarationNodes.hpp>
#include <Melon/AST/CheckNode.hpp>
#include <Melon/AST/InterpolatedStringNode.hpp>
#include <Melon/AST/UnaryOpNode.hpp>

namespace Melon
{

namespace
{

//
// static type of a dotted attribute. The attribute universe is closed, so
// its types are known without a configuration: host/compiler/project reads
// are strings, <dep>.found is boolean, <gen>.outputs is a string array.
//

auto resolve_attribute(AttributeNode* attribute) -> ResolvedType
{
  if (attribute->parts.size() < 2)
  {
    return {.kind = SemanticType::Identifier};
  }

  const auto base     = attribute->parts[0].view();
  const auto property = attribute->parts[1].view();

  if (base == "host" || base == "compiler" || base == "project")
  {
    return {.kind = SemanticType::String};
  }

  if (property == "found")
  {
    return {.kind = SemanticType::Boolean};
  }

  if (property == "outputs")
  {
    return {.kind = SemanticType::Array, .element_type = SemanticType::String};
  }

  return {.kind = SemanticType::Identifier};
}

} // namespace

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
  // an interpolated string is still semantically a string. The embedded paths
  // are resolved by the configure step; here we only report the surface type
  // so it passes property type-checks that expect String.
  //

  if (dynamic_cast<InterpolatedStringNode*>(expression))
  {
    return {.kind = SemanticType::String};
  }

  if (auto* identifier = dynamic_cast<IdentifierNode*>(expression))
  {
    return resolve_identifier(identifier, 0);
  }

  if (auto* attribute = dynamic_cast<AttributeNode*>(expression))
  {
    return resolve_attribute(attribute);
  }

  if (dynamic_cast<CheckNode*>(expression))
  {
    return {.kind = SemanticType::Boolean};
  }

  if (auto* array = dynamic_cast<ArrayNode*>(expression))
  {
    return resolve_array(array, 0);
  }

  if (dynamic_cast<UnaryOpNode*>(expression))
  {
    return {.kind = SemanticType::Boolean};
  }

  if (auto* binary = dynamic_cast<BinaryOpNode*>(expression))
  {
    //
    // `+` concatenates arrays or strings; its type is the operands' type.
    // Logical and comparison operators always yield boolean.
    //

    if (binary->op == BinaryOperator::Concat)
    {
      const auto left  = resolve(binary->left);
      const auto right = resolve(binary->right);

      if (left.kind == SemanticType::Array && right.kind == SemanticType::Array &&
          (left.element_type == right.element_type ||
           left.element_type == SemanticType::Invalid ||
           right.element_type == SemanticType::Invalid))
      {
        const auto element = left.element_type != SemanticType::Invalid ? left.element_type
                                                                        : right.element_type;

        return {.kind = SemanticType::Array, .element_type = element};
      }

      if (left.kind == SemanticType::String && right.kind == SemanticType::String)
      {
        return {.kind = SemanticType::String};
      }

      return {.kind = SemanticType::Invalid};
    }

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

auto TypeResolver::resolve_identifier(IdentifierNode* identifier, unsigned depth) -> ResolvedType
{
  //
  // identifiers bound to `let`/`option` declarations take the declared
  // value's type so e.g. `sources extra_sources + ["x.cc"]` type-checks.
  // Anything else (targets, dependencies, unbound) stays Identifier.
  //

  if (depth >= k_max_resolution_depth)
  {
    return {.kind = SemanticType::Invalid};
  }

  auto* declaration = identifier->resolved_declaration;

  if (auto* variable = dynamic_cast<VariableNode*>(declaration))
  {
    if (auto* value = variable->value)
    {
      if (auto* nested = dynamic_cast<IdentifierNode*>(value))
      {
        return resolve_identifier(nested, depth + 1);
      }

      return resolve(value);
    }
  }

  if (auto* option = dynamic_cast<OptionNode*>(declaration))
  {
    switch (option->option_type)
    {
      case OptionType::Bool:
        return {.kind = SemanticType::Boolean};
      case OptionType::Int:
        return {.kind = SemanticType::Number};
      case OptionType::String:
      case OptionType::Choice:
        return {.kind = SemanticType::String};
    }
  }

  return {.kind = SemanticType::Identifier};
}

auto TypeResolver::resolve_array(ArrayNode* array, unsigned depth) -> ResolvedType
{
  if (array->elements.empty())
  {
    return {.kind = SemanticType::Array, .element_type = SemanticType::Invalid};
  }

  //
  // homogeneous validation. String arrays may freely mix plain strings with
  // string-array-valued elements (variables, generate outputs): evaluation
  // splices the latter, so both read as Array(String) statically.
  //

  SemanticType element_type = SemanticType::Invalid;

  for (auto* element : array->elements)
  {
    const auto current = resolve(element);

    auto effective = current.kind;

    if (effective == SemanticType::Array && current.element_type == SemanticType::String)
    {
      effective = SemanticType::String;
    }

    if (element_type == SemanticType::Invalid)
    {
      element_type = effective;

      continue;
    }

    if (effective != element_type)
    {
      return {.kind = SemanticType::Invalid};
    }
  }

  if (element_type == SemanticType::Array)
  {
    //
    // elements are themselves arrays of non-strings: true nesting, rejected
    // by the array validator.
    //

    return {.kind = SemanticType::Invalid};
  }

  return {.kind = SemanticType::Array, .element_type = element_type};
}

} // namespace Melon
