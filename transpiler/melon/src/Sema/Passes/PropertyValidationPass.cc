#include <Melon/Sema/Passes/PropertyValidationPass.hpp>

#include <Melon/AST/ArrayNode.hpp>
#include <Melon/AST/BuildDirectiveNodes.hpp>
#include <Melon/AST/IdentifierNode.hpp>
#include <Melon/Diagnostics/DiagnosticBuilder.hpp>
#include <Melon/Sema/ArrayValidator.hpp>
#include <Melon/Sema/TypeResolver.hpp>
#include <Melon/Support/SuggestionEngine.hpp>

namespace Melon
{

PropertyValidationPass::PropertyValidationPass(SemanticContext&         context,
                                               const BuiltinProperties& properties)

    : m_context(context), m_properties(properties)
{
}

auto PropertyValidationPass::run(TranslationUnit& unit) -> void
{
  for (auto* statement : unit.statements)
  {
    if (statement)
    {
      statement->accept(*this);
    }
  }
}

auto PropertyValidationPass::diagnostics() const -> const std::vector<Diagnostic>&
{
  return m_diagnostics;
}

auto PropertyValidationPass::visit_fetch_content(FetchContentNode&) -> void
{
  //
  // fetch_content holds key-value arguments, not real properties from the
  // builtin registry. skip recursion to avoid spurious UnknownProperty errors.
  //
}

auto PropertyValidationPass::visit_property(PropertyNode& node) -> void
{
  const auto* schema = m_properties.find(node.name);

  if (!schema)
  {
    auto suggestion = nearest_string(node.name.view(), m_properties.names());

    auto builder =
      DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::UnknownProperty)
        .primary(node.span, "unknown property '" + std::string(node.name.view()) + "'");

    if (suggestion)
    {
      builder.help("did you mean '" + std::string(*suggestion) + "'?");
    }

    m_diagnostics.push_back(builder.build());

    return;
  }

  auto resolved = TypeResolver::resolve(node.value);

  node.value->resolved_type = resolved;

  if (resolved.kind == SemanticType::Invalid)
  {
    m_diagnostics.push_back(
      DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::MixedArrayElementTypes)
        .primary(node.value->span, "array contains incompatible element types")
        .help("array elements must share the same semantic type")
        .build());

    return;
  }

  if (schema->array)
  {
    auto* array = dynamic_cast<ArrayNode*>(node.value);

    if (!array)
    {
      m_diagnostics.push_back(
        DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::InvalidPropertyType)
          .primary(node.value->span, "invalid property value type")
          .help("expected array value")
          .build());

      return;
    }

    ArrayValidator::validate(node, *array, *schema, m_diagnostics);

    return;
  }

  if (resolved.kind != schema->type)
  {
    m_diagnostics.push_back(
      DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::InvalidPropertyType)
        .primary(node.value->span, "invalid property value type")
        .help("expected " + std::string(semantic_type_name(schema->type)))
        .build());
  }
}

} // namespace Melon
