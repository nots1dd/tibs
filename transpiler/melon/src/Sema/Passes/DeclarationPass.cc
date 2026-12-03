#include <Melon/Sema/Passes/DeclarationPass.hpp>

#include <Melon/Diagnostics/DiagnosticBuilder.hpp>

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

auto DeclarationPass::declare_symbol(SymbolKind kind, InternedString name, ASTNode& node)
  -> Symbol*
{
  auto* existing = m_current_scope->lookup_local(name);

  if (existing && kind == SymbolKind::Target && existing->kind == SymbolKind::Target)
  {
    m_diagnostics.push_back(

      DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::DuplicateTargetDeclaration)
        .primary(node.span, "duplicate target declared here")
        .secondary(existing->declaration->span, "previous declaration here")
        .help("target names are globally unique across the project and its subdirs; rename one")
        .build());

    return nullptr;
  }

  if (existing)
  {
    m_diagnostics.push_back(

      DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::DuplicateSymbolInScope)
        .primary(node.span, "duplicate symbol declared here")
        .secondary(existing->declaration->span, "previous declaration here")
        .help("rename one of the symbols")
        .build());

    return nullptr;
  }

  m_current_scope->insert(
    Symbol{.kind = kind, .name = name, .declaration = &node});

  return m_current_scope->lookup_local(name);
}

auto DeclarationPass::visit_target(TargetNode& node) -> void
{
  //
  // v2: no namespaces — every symbol lives in the shared global scope, which
  // is also what lets subdir files reference each other's targets.
  //

  declare_symbol(SymbolKind::Target, node.name, node);

  //
  // recurse into the body so `let`/`option` declarations inside conditional
  // branches still register (they share the flat project scope).
  //

  RecursiveASTVisitor::visit_target(node);
}

auto DeclarationPass::visit_option(OptionNode& node) -> void
{
  //
  // options expose themselves to interpolation (`"${asan}"`) and to
  // conditions (`if asan { ... }`). They register as Variable-kind symbols.
  //

  declare_symbol(SymbolKind::Variable, node.name, node);
}

auto DeclarationPass::visit_variable(VariableNode& node) -> void
{
  declare_symbol(SymbolKind::Variable, node.name, node);
}

auto DeclarationPass::visit_dependency(DependencyNode& node) -> void
{
  declare_symbol(SymbolKind::Dependency, node.symbol_name, node);
}

auto DeclarationPass::visit_generate(GenerateNode& node) -> void
{
  declare_symbol(SymbolKind::Generate, node.name, node);
}

} // namespace Melon
