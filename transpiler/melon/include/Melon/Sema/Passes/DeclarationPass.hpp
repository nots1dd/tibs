#pragma once

#include <vector>

#include <Melon/AST/RecursiveASTVisitor.hpp>
#include <Melon/AST/TranslationUnit.hpp>
#include <Melon/Diagnostics/Diagnostic.hpp>
#include <Melon/Sema/SemanticContext.hpp>
#include <Melon/Sema/SemanticPass.hpp>

namespace Melon
{

class DeclarationPass final : public RecursiveASTVisitor, public SemanticPass
{
public:
  explicit DeclarationPass(SemanticContext& context);

  auto run(TranslationUnit& unit) -> void override;

  [[nodiscard]]
  auto diagnostics() const -> const std::vector<Diagnostic>& override;

  auto visit_target(TargetNode& node) -> void override;

  auto visit_option(OptionNode& node) -> void override;

  auto visit_variable(VariableNode& node) -> void override;

  auto visit_dependency(DependencyNode& node) -> void override;

  auto visit_generate(GenerateNode& node) -> void override;

private:
  auto declare_symbol(SymbolKind kind, InternedString name, ASTNode& node) -> Symbol*;

  SemanticContext& m_context;

  Scope* m_current_scope = nullptr;

  std::vector<Diagnostic> m_diagnostics;
};

} // namespace Melon
