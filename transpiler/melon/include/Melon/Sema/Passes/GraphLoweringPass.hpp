#pragma once

#include <filesystem>
#include <unordered_map>
#include <vector>

#include <Melon/AST/ASTVisitor.hpp>
#include <Melon/AST/TranslationUnit.hpp>

#include <Melon/Eval/ConfigContext.hpp>
#include <Melon/Eval/Evaluator.hpp>
#include <Melon/Graph/BuildGraph.hpp>
#include <Melon/Graph/GraphContext.hpp>
#include <Melon/Lexer/SourceSpan.hpp>

namespace Melon
{

struct ArrayNode;
struct SubdirNode;

//
// lowers the resolved AST into the concrete BuildGraph. This pass *is* the
// configure step: it evaluates options, variables, conditionals,
// interpolation, feature checks, and dependency probes in source order and
// keeps only the taken branches. What remains is a flat, concrete graph.
//

class GraphLoweringPass final : public ASTVisitor
{
public:
  //
  // one parsed .melon file participating in the build. `children` maps each
  // subdir statement to the index of the unit it loaded.
  //

  struct Unit
  {
    TranslationUnit* unit = nullptr;

    std::filesystem::path dir;

    const std::unordered_map<const SubdirNode*, size_t>* children = nullptr;
  };

  GraphLoweringPass(GraphContext& context, ConfigContext& config,
                    std::vector<Diagnostic>& diagnostics);

  //
  // units[0] is the root file; every other entry was loaded via subdir.
  //

  auto run(const std::vector<Unit>& units) -> BuildGraph;

  void visit_project(ProjectNode& node) override;

  void visit_target(TargetNode& node) override;

  void visit_property(PropertyNode& node) override;

  void visit_native_block(NativeBlockNode& node) override;

  void visit_option(OptionNode& node) override;

  void visit_variable(VariableNode& node) override;

  void visit_message(MessageNode& node) override;

  void visit_conditional(ConditionalNode& node) override;

  void visit_dependency(DependencyNode& node) override;

  void visit_generate(GenerateNode& node) override;

  void visit_test(TestNode& node) override;

  void visit_subdir(SubdirNode& node) override;

  void visit_install_headers(InstallHeadersNode& node) override;

  void visit_install_data(InstallDataNode& node) override;

private:
  auto walk(const StatementList& statements) -> void;

  auto prescan_languages(const TranslationUnit& root) -> std::vector<std::string>;

  auto lower_project_property(PropertyNode& node) -> void;

  auto lower_target_property(PropertyNode& node) -> void;

  auto lower_deps(PropertyNode& node) -> void;

  auto resolve_dependency_node(DependencyNode& node) -> void;

  auto wire_pending() -> void;

  auto apply_project_defaults() -> void;

  auto emit_error(DiagnosticCode code, SourceSpan span, const std::string& message,
                  const std::string& help = "") -> void;

  //
  // a deps entry wired after the whole walk: forward references and
  // targets inside conditionals resolve against the final shell set.
  //

  struct PendingDep
  {
    BuildTarget* consumer = nullptr;

    InternedString name;

    Visibility visibility = Visibility::Private;

    SourceSpan span;
  };

  struct PendingTest
  {
    TestCase* test = nullptr;

    InternedString target_name;

    SourceSpan span;
  };

  GraphContext& m_context;

  ConfigContext& m_config;

  Evaluator m_evaluator;

  std::vector<Diagnostic>& m_diagnostics;

  BuildGraph m_graph;

  BuildTarget* m_current_target = nullptr;

  std::filesystem::path m_current_dir;

  const std::vector<Unit>* m_units = nullptr;

  size_t m_current_unit = 0;

  std::unordered_map<std::string, BuildTarget*> m_target_by_name;

  std::unordered_map<std::string, ExternalDependency*> m_dependency_by_name;

  //
  // generate outputs currently visible, mapped to their rule for edge
  // wiring. Keys are the build-dir-relative output paths.
  //

  std::unordered_map<std::string, const GenerateRule*> m_generate_outputs;

  std::vector<PendingDep> m_pending_deps;

  std::vector<PendingTest> m_pending_tests;
};

} // namespace Melon
