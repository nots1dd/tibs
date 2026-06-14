#pragma once

#include <nlohmann/json.hpp>

#include <Melon/AST/ASTVisitor.hpp>
#include <Melon/AST/TranslationUnit.hpp>

namespace Melon
{

class ASTJsonDumper : public ASTVisitor
{
public:
  auto dump(const TranslationUnit& unit) -> nlohmann::json;

  void visit_project(ProjectNode& node) override;

  void visit_target(TargetNode& node) override;

  void visit_property(PropertyNode& node) override;

  void visit_native_block(NativeBlockNode& node) override;

  void visit_option(OptionNode& node) override;

  void visit_variable(VariableNode& node) override;

  void visit_message(MessageNode& node) override;

  void visit_conditional(ConditionalNode& node) override;

  void visit_include(IncludeNode& node) override;

  void visit_fetch_content(FetchContentNode& node) override;

  void visit_literal(LiteralNode& node) override;

  void visit_array(ArrayNode& node) override;

  void visit_identifier(IdentifierNode& node) override;

  void visit_qualified_identifier(QualifiedIdentifierNode& node) override;

  void visit_namespace(NamespaceNode& node) override;

  void visit_unary_op(UnaryOpNode& node) override;

  void visit_binary_op(BinaryOpNode& node) override;

  void visit_interpolated_string(InterpolatedStringNode& node) override;

  void visit_package(PackageNode& node) override;

private:
  nlohmann::json m_current;
};

} // namespace Melon
