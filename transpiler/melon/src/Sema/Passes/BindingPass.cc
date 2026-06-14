#include <Melon/Sema/Passes/BindingPass.hpp>

#include <sstream>

#include <Melon/AST/InterpolatedStringNode.hpp>
#include <Melon/Diagnostics/DiagnosticBuilder.hpp>
#include <Melon/Support/SuggestionEngine.hpp>

namespace Melon
{

static auto qualified_name(const std::vector<InternedString>& parts) -> std::string
{
  std::stringstream stream;

  for (size_t i = 0; i < parts.size(); ++i)
  {
    if (i != 0)
    {
      stream << "::";
    }

    stream << parts[i].view();
  }

  return stream.str();
}

BindingPass::BindingPass(SemanticContext& context)

    : m_context(context)
{
}

auto BindingPass::run(TranslationUnit& unit) -> void
{
  m_current_scope = &m_context.symbols.global_scope();

  for (auto* statement : unit.statements)
  {
    if (statement)
    {
      statement->accept(*this);
    }
  }
}

auto BindingPass::diagnostics() const -> const std::vector<Diagnostic>& { return m_diagnostics; }

auto BindingPass::visit_project(ProjectNode& node) -> void
{
  auto* parent_scope = m_current_scope;

  if (auto* scope = m_context.scope_for(node))
  {
    m_current_scope = scope;
  }

  RecursiveASTVisitor::visit_project(node);

  m_current_scope = parent_scope;
}

auto BindingPass::visit_namespace(NamespaceNode& node) -> void
{
  auto* parent_scope = m_current_scope;

  if (auto* scope = m_context.scope_for(node))
  {
    m_current_scope = scope;
  }

  RecursiveASTVisitor::visit_namespace(node);

  m_current_scope = parent_scope;
}

auto BindingPass::visit_target(TargetNode& node) -> void
{
  auto* parent_scope = m_current_scope;

  if (auto* scope = m_context.scope_for(node))
  {
    m_current_scope = scope;
  }

  RecursiveASTVisitor::visit_target(node);

  m_current_scope = parent_scope;
}

auto BindingPass::visit_identifier(IdentifierNode& node) -> void
{
  auto* symbol = m_current_scope->lookup(node.name);

  //
  // unresolved
  //

  if (!symbol)
  {
    emit_unresolved_identifier(node);

    return;
  }

  bind_symbol(node, symbol);
}

auto BindingPass::visit_qualified_identifier(QualifiedIdentifierNode& node) -> void
{
  auto* symbol = resolve_qualified_identifier(node);

  if (!symbol)
  {
    return;
  }

  bind_symbol(node, symbol);
}

auto BindingPass::bind_symbol(IdentifierNode& node, Symbol* symbol) -> void
{
  node.symbol               = symbol;
  node.resolved_kind        = symbol->kind;
  node.resolved_declaration = symbol->declaration;
}

auto BindingPass::bind_symbol(QualifiedIdentifierNode& node, Symbol* symbol) -> void
{
  node.symbol               = symbol;
  node.resolved_kind        = symbol->kind;
  node.resolved_declaration = symbol->declaration;
}

auto BindingPass::resolve_qualified_identifier(QualifiedIdentifierNode& node) -> Symbol*
{
  if (node.parts.empty())
  {
    emit_unresolved_qualified_identifier(node, m_current_scope);

    return nullptr;
  }

  auto* current_symbol = m_current_scope->lookup(node.parts.front());

  if (!current_symbol)
  {
    emit_unknown_namespace(node, 0, m_current_scope);

    return nullptr;
  }

  if (node.parts.size() == 1)
  {
    return current_symbol;
  }

  if (current_symbol->kind != SymbolKind::Namespace || !current_symbol->nested_scope)
  {
    emit_invalid_qualified_lookup(node, *current_symbol);

    return nullptr;
  }

  auto* current_scope = current_symbol->nested_scope;

  for (size_t i = 1; i < node.parts.size(); ++i)
  {
    auto* symbol = current_scope->lookup_local(node.parts[i]);

    if (!symbol)
    {
      if (i + 1 == node.parts.size())
      {
        emit_unresolved_qualified_identifier(node, current_scope);
      }
      else
      {
        emit_unknown_namespace(node, i, current_scope);
      }

      return nullptr;
    }

    current_symbol = symbol;

    if (i + 1 == node.parts.size())
    {
      return current_symbol;
    }

    if (symbol->kind != SymbolKind::Namespace || !symbol->nested_scope)
    {
      emit_invalid_qualified_lookup(node, *symbol);

      return nullptr;
    }

    current_scope = symbol->nested_scope;
  }

  return current_symbol;
}

auto BindingPass::emit_unresolved_identifier(IdentifierNode& node) -> void
{
  auto references = m_context.references_for(node.name);

  //
  // when a same-named target exists in another namespace we know this is a
  // Melon-side bug and emit a hard error. For every other unresolved name we
  // emit a Warning instead: bare identifiers regularly refer to CMake
  // variables defined via raw blocks (`CMAKE_BUILD_TYPE`, `MELON_*`), and
  // PropertyValidationPass still catches kind-mismatch cases with S006.
  //

  for (const auto& reference : references)
  {
    if (!reference.symbol || !reference.symbol->declaration ||
        reference.symbol->kind != SymbolKind::Target)
    {
      continue;
    }

    auto error =

      DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::UnresolvedIdentifier)
        .primary(node.span,
                 "identifier '" + std::string(node.name.view()) + "' could not be resolved")
        .secondary(reference.symbol->declaration->span,
                   "target declared here as '" + reference.qualified_name + "'")
        .help("use '" + reference.qualified_name +
              "' or move the reference into the same namespace");

    m_diagnostics.push_back(error.build());

    return;
  }

  auto builder =

    DiagnosticBuilder(DiagnosticSeverity::Warning, DiagnosticCode::UnresolvedIdentifier)
      .primary(node.span,
               "identifier '" + std::string(node.name.view()) + "' is not declared in Melon");

  //
  // no exact-name target match: fall back to a Levenshtein-based "did you
  // mean" hint over identifiers visible from the current scope.
  //

  if (m_current_scope)
  {
    const auto candidates = m_current_scope->visible_names();

    if (auto suggestion = nearest_string(node.name.view(), candidates))
    {
      builder.help("did you mean '" + std::string(*suggestion) + "'?");

      m_diagnostics.push_back(builder.build());

      return;
    }
  }

  builder.help("CMake variables declared via raw blocks resolve at configure time");

  m_diagnostics.push_back(builder.build());
}

auto BindingPass::emit_unresolved_qualified_identifier(QualifiedIdentifierNode& node,
                                                       Scope*                  leaf_scope) -> void
{
  auto builder =

      DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::UnresolvedQualifiedIdentifier)
        .primary(node.span,
                 "qualified identifier '" + qualified_name(node.parts) + "' could not be resolved");

  if (!node.parts.empty())
  {
    auto references = m_context.references_for(node.parts.back());

    for (const auto& reference : references)
    {
      if (!reference.symbol || !reference.symbol->declaration)
      {
        continue;
      }

      builder.secondary(reference.symbol->declaration->span,
                        "symbol declared here as '" + reference.qualified_name + "'");
      builder.help("did you mean '" + reference.qualified_name + "'?");

      m_diagnostics.push_back(builder.build());

      return;
    }

    //
    // no exact-name match anywhere; try a typo suggestion against the leaf
    // scope's local symbols (the scope where the final segment was looked up).
    //

    if (leaf_scope)
    {
      const auto candidates = leaf_scope->local_names();

      if (auto suggestion = nearest_string(node.parts.back().view(), candidates))
      {
        builder.help("did you mean '" + std::string(*suggestion) + "'?");

        m_diagnostics.push_back(builder.build());

        return;
      }
    }
  }

  builder.help("check the namespace path and declaration name");

  m_diagnostics.push_back(builder.build());
}

auto BindingPass::emit_unknown_namespace(QualifiedIdentifierNode& node, size_t segment_index,
                                         Scope* search_scope) -> void
{
  const auto segment = segment_index < node.parts.size() ? std::string(node.parts[segment_index].view())
                                                        : std::string{};

  auto builder =

    DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::UnknownNamespace)
      .primary(node.span, "namespace '" + segment + "' could not be resolved");

  //
  // suggest a similarly-named namespace. for the first segment we walk parent
  // scopes since names are inherited; for nested segments only local names of
  // the failed scope are reachable.
  //

  if (search_scope && !segment.empty())
  {
    const auto candidates = segment_index == 0
                              ? search_scope->visible_names_of_kind(SymbolKind::Namespace)
                              : search_scope->local_names_of_kind(SymbolKind::Namespace);

    if (auto suggestion = nearest_string(segment, candidates))
    {
      builder.help("did you mean '" + std::string(*suggestion) + "'?");

      m_diagnostics.push_back(builder.build());

      return;
    }
  }

  builder.help("declare the namespace or fix the qualified path");

  m_diagnostics.push_back(builder.build());
}

auto BindingPass::emit_invalid_qualified_lookup(QualifiedIdentifierNode& node, Symbol& symbol)
  -> void
{
  auto builder =

    DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::InvalidQualifiedLookup)
      .primary(node.span,
               "'" + std::string(symbol.name.view()) + "' cannot be used as a namespace");

  if (symbol.declaration)
  {
    builder.secondary(symbol.declaration->span, "symbol declared here");
  }

  builder.help("only namespace symbols can appear before '::'");

  m_diagnostics.push_back(builder.build());
}

auto BindingPass::visit_interpolated_string(InterpolatedStringNode& node) -> void
{
  for (auto& segment : node.segments)
  {
    if (segment.kind != StringSegmentKind::Interpolation)
    {
      continue;
    }

    auto* symbol = m_current_scope ? m_current_scope->lookup(segment.name) : nullptr;

    if (!symbol)
    {
      //
      // emitted as Warning, not Error: many legitimate interpolations refer
      // to CMake variables created inside raw blocks (e.g. ${CMAKE_BUILD_TYPE},
      // ${MELON_SANITIZER_FLAGS}) that Melon's symbol table cannot see. The
      // typo hint stays useful for catches like ${prefiks} → ${prefix}, but
      // an unresolved name no longer stops the build.
      //

      auto builder =

        DiagnosticBuilder(DiagnosticSeverity::Warning, DiagnosticCode::UnresolvedIdentifier)
          .primary(node.span,
                   "identifier '" + std::string(segment.name.view()) +
                     "' in interpolation is not declared in Melon");

      if (m_current_scope)
      {
        const auto candidates = m_current_scope->visible_names();

        if (auto suggestion = nearest_string(segment.name.view(), candidates))
        {
          builder.help("did you mean '${" + std::string(*suggestion) + "}'?");
        }
        else
        {
          builder.help("CMake variables declared via raw blocks resolve at configure time");
        }
      }

      m_diagnostics.push_back(builder.build());

      continue;
    }

    segment.symbol        = symbol;
    segment.resolved_kind = symbol->kind;
  }
}

} // namespace Melon
