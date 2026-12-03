#include <Melon/AST/IdentifierNode.hpp>
#include <Melon/AST/LiteralNode.hpp>
#include <Melon/Diagnostics/DiagnosticBuilder.hpp>
#include <Melon/Sema/ArrayValidator.hpp>
#include <Melon/Sema/TypeResolver.hpp>

namespace Melon
{

static auto emit_invalid_element(std::vector<Diagnostic>& diagnostics, ExpressionNode* element,
                                 SemanticType expected) -> void
{
  diagnostics.push_back(
    DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::InvalidPropertyType)
      .primary(element->span, "invalid array element type")
      .help("expected element of type '" + std::string(semantic_type_name(expected)) + "'")
      .build());
}

auto ArrayValidator::validate(PropertyNode& property, ArrayNode& array,
                              const PropertySchema& schema, std::vector<Diagnostic>& diagnostics)
  -> void
{
  for (auto* element : array.elements)
  {
    auto resolved = TypeResolver::resolve(element);

    //
    // recursive semantic type persistence
    //

    element->resolved_type = resolved;

    //
    // nested array rejection — except string-valued arrays (a variable
    // holding a list, a generate block's outputs), which splice into string
    // arrays at evaluation time.
    //

    if (resolved.kind == SemanticType::Array)
    {
      //
      // string-valued arrays splice into string arrays at evaluation time —
      // but only through indirection (a variable, a generate block's
      // outputs). A literal [ ... ] element is true nesting and rejected.
      //

      const bool spliceable = schema.type == SemanticType::String &&
                              resolved.element_type == SemanticType::String &&
                              dynamic_cast<ArrayNode*>(element) == nullptr;

      if (spliceable)
      {
        continue;
      }

      diagnostics.push_back(
        DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::NestedArrayNotAllowed)
          .primary(element->span, "nested arrays are not supported")
          .help("flatten the array elements")
          .build());

      continue;
    }

    //
    // scalar element type validation
    //

    if (resolved.kind != schema.type)
    {
      emit_invalid_element(diagnostics, element, schema.type);

      continue;
    }
  }
}

} // namespace Melon
