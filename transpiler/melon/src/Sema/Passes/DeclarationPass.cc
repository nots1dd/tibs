#include <Melon/Sema/Passes/DeclarationPass.hpp>
#include <Melon/Diagnostics/DiagnosticBuilder.hpp>
#include <sstream>

namespace Melon
{

DeclarationPass::DeclarationPass(SemanticContext& context)

    : m_context(context)
{
}

auto DeclarationPass::run(TranslationUnit& unit) -> void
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

auto DeclarationPass::diagnostics() const -> const std::vector<Diagnostic>&
{
  return m_diagnostics;
}

auto DeclarationPass::declare_scope_symbol(SymbolKind kind, InternedString name, ASTNode& node,
                                           Scope* nested_scope) -> Symbol*
{
  auto* existing = m_current_scope->lookup_local(name);

  if (existing && kind == SymbolKind::Target && existing->kind == SymbolKind::Target)
  {
    auto diagnostic =

      DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::DuplicateTargetDeclaration)
        .primary(node.span, "duplicate target declared here")
        .secondary(existing->declaration->span, "previous declaration here")
        .help("rename one of the targets")
        .build();

    m_diagnostics.push_back(std::move(diagnostic));

    return nullptr;
  }

  if (existing)
  {
    auto diagnostic =

      DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::DuplicateSymbolInScope)
        .primary(node.span, "duplicate symbol declared here")
        .secondary(existing->declaration->span, "previous declaration here")
        .help("rename one of the symbols")
        .build();

    m_diagnostics.push_back(std::move(diagnostic));

    return nullptr;
  }

  //
  // register symbol
  //

  m_current_scope->insert(
    Symbol{.kind = kind, .name = name, .nested_scope = nested_scope, .declaration = &node});

  return m_current_scope->lookup_local(name);
}

auto DeclarationPass::visit_project(ProjectNode& node) -> void
{
  auto* parent_scope = m_current_scope;
  auto* project_scope = m_context.make_scope(node, ScopeKind::Project, parent_scope);

  m_current_scope = project_scope;

  RecursiveASTVisitor::visit_project(node);

  m_current_scope = parent_scope;
}

auto DeclarationPass::visit_namespace(NamespaceNode& node) -> void
{
  auto* namespace_scope = m_context.make_scope(node, ScopeKind::Namespace, m_current_scope);

  node.symbol = declare_scope_symbol(SymbolKind::Namespace, node.name, node, namespace_scope);

  if (node.symbol)
  {
    m_context.register_symbol_reference(node.name, source_qualified_name(node.name), node.symbol);
  }

  auto* parent_scope = m_current_scope;

  m_current_scope = namespace_scope;
  m_scope_path.push_back(node.name);

  RecursiveASTVisitor::visit_namespace(node);

  m_scope_path.pop_back();
  m_current_scope = parent_scope;
}

auto DeclarationPass::visit_target(TargetNode& node) -> void
{
  auto* target_scope = m_context.make_scope(node, ScopeKind::Target, m_current_scope);

  node.qualified_name = qualified_target_name(node.name);

  node.symbol = declare_scope_symbol(SymbolKind::Target, node.name, node, target_scope);

  if (!node.symbol)
  {
    return;
  }

  m_context.register_symbol_reference(node.name, source_qualified_name(node.name), node.symbol);

  auto* parent_scope = m_current_scope;

  m_current_scope = target_scope;

  RecursiveASTVisitor::visit_target(node);

  m_current_scope = parent_scope;
}

auto DeclarationPass::visit_option(OptionNode& node) -> void
{
  //
  // options expose themselves to interpolation (`"${enable_tests}"`) and to
  // conditions (`if enable_tests { ... }`). We treat them as Variable-kind
  // symbols since semantically they are just settable build flags.
  //

  auto* symbol = declare_scope_symbol(SymbolKind::Variable, node.name, node, /*nested_scope=*/nullptr);

  if (symbol)
  {
    m_context.register_symbol_reference(node.name, source_qualified_name(node.name), symbol);
  }
}

auto DeclarationPass::visit_variable(VariableNode& node) -> void
{
  //
  // `let` bindings register as Variable-kind symbols for the same reason as
  // options: interpolation and condition use sites need to resolve them.
  //

  auto* symbol = declare_scope_symbol(SymbolKind::Variable, node.name, node, /*nested_scope=*/nullptr);

  if (symbol)
  {
    m_context.register_symbol_reference(node.name, source_qualified_name(node.name), symbol);
  }
}

auto DeclarationPass::qualified_target_name(InternedString name) const -> std::string
{
  if (m_scope_path.empty())
  {
    return std::string(name.view());
  }

  std::stringstream stream;

  for (const auto& segment : m_scope_path)
  {
    stream << segment.view() << "__";
  }

  stream << name.view();

  return stream.str();
}

auto DeclarationPass::source_qualified_name(InternedString name) const -> std::string
{
  if (m_scope_path.empty())
  {
    return std::string(name.view());
  }

  std::stringstream stream;

  for (size_t i = 0; i < m_scope_path.size(); ++i)
  {
    if (i != 0)
    {
      stream << "::";
    }

    stream << m_scope_path[i].view();
  }

  stream << "::" << name.view();

  return stream.str();
}

} // namespace Melon
