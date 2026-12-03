#include <Melon/Sema/Passes/PropertyValidationPass.hpp>

#include <Melon/AST/ArrayNode.hpp>
#include <Melon/AST/DeclarationNodes.hpp>
#include <Melon/AST/IdentifierNode.hpp>
#include <Melon/AST/InterpolatedStringNode.hpp>
#include <Melon/Diagnostics/DiagnosticBuilder.hpp>
#include <Melon/Sema/ArrayValidator.hpp>
#include <Melon/Sema/TypeResolver.hpp>
#include <Melon/Support/SuggestionEngine.hpp>

namespace Melon
{

PropertyValidationPass::PropertyValidationPass(SemanticContext&         context,
                                               const BuiltinProperties& properties, bool is_root)

    : m_context(context), m_properties(properties), m_is_root(is_root)
{
}

auto PropertyValidationPass::check_file_structure(TranslationUnit& unit) -> bool
{
  //
  // file-structure rules: the root file holds exactly one project block and
  // nothing else at top level; subdir child files must not declare one.
  //

  size_t projects = 0;

  const StatementNode* first_decl = nullptr;

  for (auto* statement : unit.statements)
  {
    if (!statement)
    {
      continue;
    }

    if (statement->kind == ASTNodeKind::Project)
    {
      ++projects;

      continue;
    }

    //
    // target-like declarations in a project-less file strongly suggest a
    // subdir child being transpiled directly
    //

    switch (statement->kind)
    {
      case ASTNodeKind::Target:
      case ASTNodeKind::Dependency:
      case ASTNodeKind::Generate:
      case ASTNodeKind::Test:
      case ASTNodeKind::Subdir:
      case ASTNodeKind::InstallHeaders:
      case ASTNodeKind::InstallData:
        if (!first_decl)
        {
          first_decl = statement;
        }
        break;

      default:
        break;
    }
  }

  if (m_is_root && projects == 0)
  {
    if (first_decl)
    {
      m_diagnostics.push_back(
        DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ProjectFileStructure)
          .primary(first_decl->span,
                   "this file declares build statements but has no project block")
          .help("this looks like a subdir child file — run melon on the root melon.build "
                "(the one containing project \"...\" { ... }) instead")
          .build());
    }
    else
    {
      m_diagnostics.push_back(
        DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ProjectFileStructure)
          .primary({}, "root file has no project block")
          .help("wrap the file's contents in a single project \"name\" { ... } block")
          .build());
    }

    return false;
  }

  if (m_is_root && projects != 1)
  {
    m_diagnostics.push_back(
      DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ProjectFileStructure)
        .primary({}, "root file has more than one project block")
        .help("merge them into a single project \"name\" { ... } block")
        .build());

    return false;
  }

  if (!m_is_root && projects != 0)
  {
    m_diagnostics.push_back(
      DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ProjectFileStructure)
        .primary({}, "subdir child file must not declare a project block")
        .help("the project block lives in the root .melon file only")
        .build());

    return false;
  }

  if (m_is_root)
  {
    bool clean = true;

    for (auto* statement : unit.statements)
    {
      if (statement && statement->kind != ASTNodeKind::Project)
      {
        m_diagnostics.push_back(
          DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ProjectFileStructure)
            .primary(statement->span, "statement outside the project block")
            .help("move this statement inside project \"...\" { ... }")
            .build());

        clean = false;
      }
    }

    return clean;
  }

  return true;
}

auto PropertyValidationPass::run(TranslationUnit& unit) -> void
{
  //
  // the pipeline runs check_file_structure before any other pass, so by the
  // time run() executes the structure is known-good.
  //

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

auto PropertyValidationPass::visit_project(ProjectNode& node) -> void
{
  auto previous = m_scope;

  m_scope = PropertyScope::Project;

  RecursiveASTVisitor::visit_project(node);

  m_scope = previous;
}

auto PropertyValidationPass::visit_target(TargetNode& node) -> void
{
  auto previous_scope = m_scope;
  auto previous_type  = m_target_type;

  m_scope       = PropertyScope::Target;
  m_target_type = node.type;

  //
  // interface targets carry usage requirements only — reject sources up
  // front rather than at backend validation.
  //

  if (node.type == TargetType::Interface)
  {
    for (auto* statement : node.statements)
    {
      auto* property = dynamic_cast<PropertyNode*>(statement);

      if (property && property->name.view() == "sources")
      {
        m_diagnostics.push_back(
          DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::InterfaceTargetSources)
            .primary(property->span, "interface target '" + std::string(node.name.view()) +
                                       "' cannot declare sources")
            .help("interface targets carry include_dirs, defines, compile_options, link_options "
                  "and deps only")
            .build());
      }
    }
  }

  RecursiveASTVisitor::visit_target(node);

  m_scope       = previous_scope;
  m_target_type = previous_type;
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

  //
  // scope check
  //

  const bool scope_ok = schema->scope == PropertyScope::ProjectAndTarget ||
                        (schema->scope == PropertyScope::Project &&
                         m_scope == PropertyScope::Project) ||
                        (schema->scope == PropertyScope::Target && m_scope == PropertyScope::Target);

  if (!scope_ok)
  {
    m_diagnostics.push_back(
      DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::UnknownProperty)
        .primary(node.span,
                 "property '" + std::string(node.name.view()) +
                   "' is not valid in this scope")
        .help(schema->scope == PropertyScope::Project
                ? "this property belongs directly inside the project block"
                : "this property belongs inside a target body")
        .build());

    return;
  }

  //
  // visibility modifier check
  //

  if (node.visibility != Visibility::Default && !schema->supports_visibility)
  {
    m_diagnostics.push_back(
      DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::InvalidPropertyType)
        .primary(node.span,
                 "property '" + std::string(node.name.view()) +
                   "' does not take a visibility modifier")
        .help("remove public/private/interface")
        .build());

    return;
  }

  //
  // deps is heterogeneous: identifiers name targets or dependencies,
  // strings are raw system libraries. Validate per element.
  //

  if (schema->type == SemanticType::Any)
  {
    validate_deps(node);

    return;
  }

  validate_property_value(node, *schema);
}

auto PropertyValidationPass::validate_property_value(PropertyNode&         node,
                                                     const PropertySchema& schema) -> void
{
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

  if (schema.array)
  {
    auto* array = dynamic_cast<ArrayNode*>(node.value);

    //
    // a concatenation that resolves to an array type is also acceptable
    // (e.g. `sources base + ["x.cc"]`).
    //

    if (!array)
    {
      if (resolved.kind == SemanticType::Array)
      {
        return;
      }

      m_diagnostics.push_back(
        DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::InvalidPropertyType)
          .primary(node.value->span, "invalid property value type")
          .help("expected array value")
          .build());

      return;
    }

    ArrayValidator::validate(node, *array, schema, m_diagnostics);

    return;
  }

  if (resolved.kind != schema.type)
  {
    m_diagnostics.push_back(
      DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::InvalidPropertyType)
        .primary(node.value->span, "invalid property value type")
        .help("expected " + std::string(semantic_type_name(schema.type)))
        .build());
  }
}

auto PropertyValidationPass::validate_deps(PropertyNode& node) -> void
{
  auto* array = dynamic_cast<ArrayNode*>(node.value);

  if (!array)
  {
    m_diagnostics.push_back(
      DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::InvalidPropertyType)
        .primary(node.value->span, "deps requires an array")
        .help("write deps [ target_or_dependency, \"system_lib\" ]")
        .build());

    return;
  }

  for (auto* element : array->elements)
  {
    element->resolved_type = TypeResolver::resolve(element);

    if (element->resolved_type.kind == SemanticType::Array)
    {
      m_diagnostics.push_back(
        DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::NestedArrayNotAllowed)
          .primary(element->span, "nested arrays are not supported")
          .help("flatten the array elements")
          .build());

      continue;
    }

    //
    // raw system library names pass through as strings.
    //

    if (element->resolved_type.kind == SemanticType::String)
    {
      continue;
    }

    if (auto* identifier = dynamic_cast<IdentifierNode*>(element))
    {
      if (!identifier->symbol)
      {
        //
        // BindingPass already emitted S002 for the unresolved name.
        //

        continue;
      }

      if (identifier->resolved_kind != SymbolKind::Target &&
          identifier->resolved_kind != SymbolKind::Dependency)
      {
        m_diagnostics.push_back(
          DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::InvalidIdentifierReference)
            .primary(element->span,
                     "'" + std::string(identifier->name.view()) +
                       "' is not a target or dependency")
            .help("deps elements are targets, declared dependencies, or quoted system libraries")
            .build());
      }

      continue;
    }

    m_diagnostics.push_back(
      DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::InvalidPropertyType)
        .primary(element->span, "invalid deps element")
        .help("deps elements are target/dependency identifiers or quoted system libraries")
        .build());
  }
}

auto PropertyValidationPass::visit_option(OptionNode& node) -> void
{
  RecursiveASTVisitor::visit_option(node);

  auto* literal = dynamic_cast<LiteralNode*>(node.default_value);

  if (!literal)
  {
    m_diagnostics.push_back(
      DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::OptionTypeMismatch)
        .primary(node.default_value->span, "option default must be a literal")
        .help("use a literal matching the option type, e.g. true, 8, \"debug\"")
        .build());

    return;
  }

  auto matches = [&]() -> bool
  {
    switch (node.option_type)
    {
      case OptionType::Bool:
        return std::holds_alternative<bool>(literal->value);

      case OptionType::Int:
        return std::holds_alternative<std::int64_t>(literal->value);

      case OptionType::String:
      case OptionType::Choice:
        return std::holds_alternative<std::string>(literal->value);
    }

    return false;
  }();

  if (!matches)
  {
    m_diagnostics.push_back(
      DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::OptionTypeMismatch)
        .primary(node.default_value->span,
                 "default value does not match the option type")
        .help("the default must be a literal of the declared type")
        .build());

    return;
  }

  if (node.option_type == OptionType::Choice)
  {
    const auto& value = std::get<std::string>(literal->value);

    bool listed = false;

    for (const auto& choice : node.choices)
    {
      if (choice == value)
      {
        listed = true;
        break;
      }
    }

    if (!listed)
    {
      auto builder =
        DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::InvalidChoiceDefault)
          .primary(node.default_value->span,
                   "default '" + value + "' is not one of the declared choices");

      std::vector<std::string_view> candidates;

      candidates.reserve(node.choices.size());

      for (const auto& choice : node.choices)
      {
        candidates.push_back(choice);
      }

      if (auto suggestion = nearest_string(value, candidates))
      {
        builder.help("did you mean '" + std::string(*suggestion) + "'?");
      }

      m_diagnostics.push_back(builder.build());
    }
  }
}

} // namespace Melon
