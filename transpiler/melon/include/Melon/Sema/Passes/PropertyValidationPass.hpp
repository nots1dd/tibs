#pragma once

#include <vector>

#include <Melon/AST/RecursiveASTVisitor.hpp>
#include <Melon/AST/TranslationUnit.hpp>
#include <Melon/Diagnostics/Diagnostic.hpp>

#include <Melon/Sema/BuiltinProperties.hpp>
#include <Melon/Sema/SemanticContext.hpp>
#include <Melon/Sema/SemanticPass.hpp>

namespace Melon
{

class PropertyValidationPass final : public RecursiveASTVisitor, public SemanticPass
{
public:
  //
  // `is_root` distinguishes the root .melon file (exactly one project block,
  // no other top-level statements) from subdir child files (no project
  // block allowed).
  //

  PropertyValidationPass(SemanticContext& context, const BuiltinProperties& properties,
                         bool is_root = true);

  auto run(TranslationUnit& unit) -> void override;

  //
  // file-structure rule (S021): the root file holds exactly one project
  // block and nothing else at top level; subdir child files must not
  // declare one. The pipeline runs this before every other semantic pass so
  // a structural failure does not cascade into binding noise. Returns false
  // when the structure is invalid.
  //

  auto check_file_structure(TranslationUnit& unit) -> bool;

  [[nodiscard]]
  auto diagnostics() const -> const std::vector<Diagnostic>& override;

  auto visit_project(ProjectNode& node) -> void override;

  auto visit_target(TargetNode& node) -> void override;

  auto visit_property(PropertyNode& node) -> void override;

  auto visit_option(OptionNode& node) -> void override;

private:
  auto validate_property_value(PropertyNode& node, const PropertySchema& schema) -> void;

  auto validate_deps(PropertyNode& node) -> void;

  SemanticContext& m_context;

  const BuiltinProperties& m_properties;

  bool m_is_root = true;

  PropertyScope m_scope = PropertyScope::Project;

  TargetType m_target_type = TargetType::Executable;

  std::vector<Diagnostic> m_diagnostics;
};

} // namespace Melon
