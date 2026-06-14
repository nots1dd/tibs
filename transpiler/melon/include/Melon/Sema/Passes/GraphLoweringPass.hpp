#pragma once

#include <functional>
#include <optional>
#include <unordered_map>

#include <Melon/AST/ASTVisitor.hpp>
#include <Melon/AST/TranslationUnit.hpp>

#include <Melon/Graph/BuildGraph.hpp>
#include <Melon/Graph/GraphContext.hpp>
#include <Melon/Lexer/SourceSpan.hpp>

namespace Melon
{

struct ArrayNode;

class GraphLoweringPass final : public ASTVisitor
{
public:
  explicit GraphLoweringPass(GraphContext& context);

  auto run(TranslationUnit& unit) -> BuildGraph;

  //
  // visitors
  //

  void visit_project(ProjectNode& node) override;

  void visit_property(PropertyNode& node) override;

  void visit_native_block(NativeBlockNode& node) override;

  void visit_option(OptionNode& node) override;

  void visit_variable(VariableNode& node) override;

  void visit_message(MessageNode& node) override;

  void visit_conditional(ConditionalNode& node) override;

  void visit_include(IncludeNode& node) override;

  void visit_fetch_content(FetchContentNode& node) override;

  void visit_package(PackageNode& node) override;

private:
  //
  // phase 1:
  // target declarations
  //

  auto lower_target_declaration(TargetNode& node) -> void;

  auto lower_target_declarations(const StatementList& statements) -> void;

  //
  // helpers
  //

  auto lower_string_array(ArrayNode* array) -> std::vector<std::string>;

  //
  // walks the array literal stored on `node.value`, rendering each element
  // via render_string (which understands both plain LiteralNode strings and
  // InterpolatedStringNode segments) and handing the result + element span
  // to `emit`. Silently no-ops if `node.value` is not an array. Centralises
  // what used to be six near-identical loops in visit_property.
  //

  auto collect_strings(PropertyNode&                                          node,
                       const std::function<void(std::string, SourceSpan)>& emit) -> void;

  auto target_declaration(ExpressionNode* expression) -> TargetNode*;

  auto expression_to_string(ExpressionNode* expression) -> std::string;

  auto lower_directive(StatementNode* statement) -> std::optional<BuildDirective>;

  auto lower_directives(const StatementList& statements) -> std::vector<BuildDirective>;

  auto absorb_directive(StatementNode* statement) -> void;

private:
  GraphContext& m_context;

  BuildGraph m_graph;

  BuildTarget* m_current_target = nullptr;

  //
  // target lookup table
  //

  std::unordered_map<TargetNode*, BuildTarget*> m_targets;

  //
  // graph target -> ast target
  //
  // used for phase 2 property/dependency lowering
  //

  std::unordered_map<BuildTarget*, TargetNode*> m_ast_targets;
};

} // namespace Melon
