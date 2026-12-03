#pragma once

#include <vector>

#include <Melon/AST/RecursiveASTVisitor.hpp>
#include <Melon/AST/TranslationUnit.hpp>
#include <Melon/Diagnostics/Diagnostic.hpp>
#include <Melon/Sema/SemanticContext.hpp>
#include <Melon/Sema/SemanticPass.hpp>

namespace Melon
{

class BindingPass final : public RecursiveASTVisitor, public SemanticPass
{
public:
  explicit BindingPass(SemanticContext& context);

  auto run(TranslationUnit& unit) -> void override;

  [[nodiscard]]
  auto diagnostics() const -> const std::vector<Diagnostic>& override;

  auto visit_identifier(IdentifierNode& node) -> void override;

  auto visit_property(PropertyNode& node) -> void override;

  auto visit_attribute(AttributeNode& node) -> void override;

  auto visit_check(CheckNode& node) -> void override;

  auto visit_test(TestNode& node) -> void override;

private:
  auto emit_unresolved_identifier(IdentifierNode& node) -> void;

  SemanticContext& m_context;

  Scope* m_current_scope = nullptr;

  std::vector<Diagnostic> m_diagnostics;
};

} // namespace Melon
