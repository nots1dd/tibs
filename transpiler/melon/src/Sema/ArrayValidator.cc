#include <Melon/AST/IdentifierNode.hpp>
#include <Melon/AST/LiteralNode.hpp>
#include <Melon/AST/QualifiedIdentifierNode.hpp>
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
  //
  // nested arrays unsupported
  //

  for (auto* element : array.elements)
  {
    auto resolved = TypeResolver::resolve(element);

    //
    // recursive semantic type persistence
    //

    element->resolved_type = resolved;

    //
    // nested array rejection
    //

    if (resolved.kind == SemanticType::Array)
    {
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

    //
    // identifier semantic validation
    //

    if (schema.requires_symbol_kind)
    {
      SymbolKind kind = SymbolKind::Project;
      bool has_symbol = false;

      auto* identifier = dynamic_cast<IdentifierNode*>(element);

      if (identifier)
      {
        has_symbol = identifier->resolved_declaration != nullptr;
        kind       = identifier->resolved_kind;
      }
      else if (auto* qualified = dynamic_cast<QualifiedIdentifierNode*>(element))
      {
        has_symbol = qualified->resolved_declaration != nullptr;
        kind       = qualified->resolved_kind;
      }

      if (!has_symbol)
      {
        continue;
      }

      if (kind != schema.symbol_kind)
      {
        diagnostics.push_back(
          DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::InvalidIdentifierReference)
            .primary(element->span, "identifier resolves to incompatible symbol kind")
            .help("expected target identifier")
            .build());
      }
    }
  }
}

} // namespace Melon
