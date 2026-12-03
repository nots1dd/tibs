#include <Melon/Sema/Passes/BindingPass.hpp>

#include <span>

#include <Melon/AST/TestNode.hpp>
#include <Melon/Diagnostics/DiagnosticBuilder.hpp>
#include <Melon/Support/SuggestionEngine.hpp>

namespace Melon
{

namespace
{

constexpr std::string_view kCheckKinds[] = {"has_header", "has_function", "has_flag"};

constexpr std::string_view kHostAttributes[] = {"os", "arch"};

constexpr std::string_view kCompilerAttributes[] = {"id", "version"};

constexpr std::string_view kProjectAttributes[] = {"name", "version"};

auto contains(std::span<const std::string_view> haystack, std::string_view needle) -> bool
{
  for (auto entry : haystack)
  {
    if (entry == needle)
    {
      return true;
    }
  }

  return false;
}

auto dotted_name(const std::vector<InternedString>& parts) -> std::string
{
  std::string result;

  for (size_t i = 0; i < parts.size(); ++i)
  {
    if (i != 0)
    {
      result += '.';
    }

    result += parts[i].view();
  }

  return result;
}

} // namespace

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

auto BindingPass::visit_property(PropertyNode& node) -> void
{
  //
  // `languages [cpp]` entries are declarative tokens naming toolchains, not
  // symbol references — skip binding them.
  //

  if (node.name.view() == "languages")
  {
    return;
  }

  RecursiveASTVisitor::visit_property(node);
}

auto BindingPass::visit_identifier(IdentifierNode& node) -> void
{
  auto* symbol = m_current_scope->lookup(node.name);

  if (!symbol)
  {
    emit_unresolved_identifier(node);

    return;
  }

  node.symbol               = symbol;
  node.resolved_kind        = symbol->kind;
  node.resolved_declaration = symbol->declaration;
}

auto BindingPass::visit_attribute(AttributeNode& node) -> void
{
  //
  // attribute validation: the builtin namespaces have a closed attribute
  // set; dependency and generate bases resolve through the symbol table and
  // expose `.found` / `.outputs` respectively.
  //

  const auto base = node.parts.front().view();

  auto wrong = [&](const std::string& help)
  {
    m_diagnostics.push_back(
      DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::UnknownAttribute)
        .primary(node.span, "unknown attribute '" + dotted_name(node.parts) + "'")
        .help(help)
        .build());
  };

  if (base == "host")
  {
    if (node.parts.size() != 2 || !contains(kHostAttributes, node.parts[1].view()))
    {
      wrong("host attributes: host.os, host.arch");
    }

    return;
  }

  if (base == "compiler")
  {
    if (node.parts.size() != 2 || !contains(kCompilerAttributes, node.parts[1].view()))
    {
      wrong("compiler attributes: compiler.id, compiler.version");
    }

    return;
  }

  if (base == "project")
  {
    if (node.parts.size() != 2 || !contains(kProjectAttributes, node.parts[1].view()))
    {
      wrong("project attributes: project.name, project.version");
    }

    return;
  }

  auto* symbol = m_current_scope->lookup(node.parts.front());

  if (!symbol)
  {
    wrong("'" + std::string(base) +
          "' is not a declared dependency or generate block, and not a builtin namespace "
          "(host, compiler, project)");

    return;
  }

  if (symbol->kind == SymbolKind::Dependency)
  {
    if (node.parts.size() != 2 || node.parts[1].view() != "found")
    {
      wrong("dependency attributes: " + std::string(base) + ".found");

      return;
    }

    node.base_symbol = symbol;

    return;
  }

  if (symbol->kind == SymbolKind::Generate)
  {
    if (node.parts.size() != 2 || node.parts[1].view() != "outputs")
    {
      wrong("generate attributes: " + std::string(base) + ".outputs");

      return;
    }

    node.base_symbol = symbol;

    return;
  }

  wrong("'" + std::string(base) + "' is a " +
        (symbol->kind == SymbolKind::Target ? "target" : "variable") +
        " and does not expose attributes");
}

auto BindingPass::visit_check(CheckNode& node) -> void
{
  if (!contains(kCheckKinds, node.check_kind.view()))
  {
    auto builder =

      DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::UnknownCheckKind)
        .primary(node.span, "unknown check kind '" + std::string(node.check_kind.view()) + "'");

    if (auto suggestion = nearest_string(node.check_kind.view(), kCheckKinds))
    {
      builder.help("did you mean '" + std::string(*suggestion) + "'?");
    }
    else
    {
      builder.help("valid checks: has_header, has_function, has_flag");
    }

    m_diagnostics.push_back(builder.build());
  }

  RecursiveASTVisitor::visit_check(node);
}

auto BindingPass::visit_test(TestNode& node) -> void
{
  RecursiveASTVisitor::visit_test(node);

  //
  // `run` must name an executable-capable target. The identifier was bound
  // by the recursion above; a missing symbol already raised S002.
  //

  if (node.run_target && node.run_target->symbol &&
      node.run_target->resolved_kind != SymbolKind::Target)
  {
    m_diagnostics.push_back(
      DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::InvalidIdentifierReference)
        .primary(node.run_target->span,
                 "'" + std::string(node.run_target->name.view()) + "' is not a target")
        .help("run names an executable target, e.g. run lexer_tests")
        .build());
  }
}

auto BindingPass::emit_unresolved_identifier(IdentifierNode& node) -> void
{
  //
  // v2: unresolved identifiers are always hard errors. There is no backend
  // variable passthrough — backend variables belong in raw blocks.
  //

  auto builder =

    DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::UnresolvedIdentifier)
      .primary(node.span,
               "identifier '" + std::string(node.name.view()) + "' could not be resolved");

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

  builder.help("declare it with let/option/dependency/generate, or use a raw block for "
               "backend-side variables");

  m_diagnostics.push_back(builder.build());
}

} // namespace Melon
