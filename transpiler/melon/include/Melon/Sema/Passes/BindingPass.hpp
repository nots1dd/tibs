#pragma once

#include <vector>

#include <Melon/AST/RecursiveASTVisitor.hpp>
#include <Melon/Sema/SemanticPass.hpp>
#include <Melon/Diagnostics/Diagnostic.hpp>
#include <Melon/Sema/SemanticContext.hpp>
#include <Melon/AST/TranslationUnit.hpp>

namespace Melon
{

class BindingPass final : public RecursiveASTVisitor, public SemanticPass
{
public:
  explicit BindingPass(SemanticContext& context);

  auto run(TranslationUnit& unit) -> void override;

  [[nodiscard]]
  auto diagnostics() const -> const std::vector<Diagnostic>& override;

  auto visit_project(ProjectNode& node) -> void override;

  auto visit_namespace(NamespaceNode& node) -> void override;

  auto visit_target(TargetNode& node) -> void override;

  auto visit_identifier(IdentifierNode& node) -> void override;

  auto visit_qualified_identifier(QualifiedIdentifierNode& node) -> void override;

  auto visit_interpolated_string(InterpolatedStringNode& node) -> void override;

private:
  auto bind_symbol(IdentifierNode& node, Symbol* symbol) -> void;

  auto bind_symbol(QualifiedIdentifierNode& node, Symbol* symbol) -> void;

  auto resolve_qualified_identifier(QualifiedIdentifierNode& node) -> Symbol*;

  auto emit_unresolved_identifier(IdentifierNode& node) -> void;

  auto emit_unresolved_qualified_identifier(QualifiedIdentifierNode& node, Scope* leaf_scope)
    -> void;

  auto emit_unknown_namespace(QualifiedIdentifierNode& node, size_t segment_index,
                              Scope* search_scope) -> void;

  auto emit_invalid_qualified_lookup(QualifiedIdentifierNode& node, Symbol& symbol) -> void;

  SemanticContext& m_context;

  Scope* m_current_scope = nullptr;

  std::vector<Diagnostic> m_diagnostics;
};

} // namespace Melon
