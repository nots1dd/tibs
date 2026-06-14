#pragma once

#include <vector>

#include <Melon/AST/RecursiveASTVisitor.hpp>
#include <Melon/AST/TranslationUnit.hpp>
#include <Melon/Diagnostics/Diagnostic.hpp>

#include <Melon/Sema/BuiltinProperties.hpp>
#include <Melon/Sema/SemanticPass.hpp>
#include <Melon/Sema/SemanticContext.hpp>

namespace Melon
{

class PropertyValidationPass final : public RecursiveASTVisitor, public SemanticPass
{
public:
  PropertyValidationPass(SemanticContext& context, const BuiltinProperties& properties);

  auto run(TranslationUnit& unit) -> void override;

  [[nodiscard]]
  auto diagnostics() const -> const std::vector<Diagnostic>& override;

  auto visit_property(PropertyNode& node) -> void override;

  auto visit_fetch_content(FetchContentNode& node) -> void override;

private:
  SemanticContext& m_context;

  const BuiltinProperties& m_properties;

  std::vector<Diagnostic> m_diagnostics;
};

} // namespace Melon
