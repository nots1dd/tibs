#pragma once

#include <ostream>

#include <Melon/AST/ASTVisitor.hpp>
#include <Melon/AST/TranslationUnit.hpp>

namespace Melon
{

class ASTPrinter : public ASTVisitor
{
public:
  explicit ASTPrinter(std::ostream& stream);

  void print(const TranslationUnit& unit);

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

  void visit_literal(LiteralNode& node) override;

  void visit_array(ArrayNode& node) override;

  void visit_identifier(IdentifierNode& node) override;

  void visit_attribute(AttributeNode& node) override;

  void visit_check(CheckNode& node) override;

  void visit_unary_op(UnaryOpNode& node) override;

  void visit_binary_op(BinaryOpNode& node) override;

  void visit_interpolated_string(InterpolatedStringNode& node) override;

  static auto to_string(const TranslationUnit& unit) -> std::string;

private:
  void indent();

private:
  std::ostream& m_stream;

  size_t m_indent = 0;
};

} // namespace Melon
