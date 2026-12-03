#pragma once

namespace Melon
{

struct ProjectNode;
struct TargetNode;
struct PropertyNode;
struct NativeBlockNode;
struct OptionNode;
struct VariableNode;
struct MessageNode;
struct ConditionalNode;
struct DependencyNode;
struct GenerateNode;
struct TestNode;
struct SubdirNode;
struct InstallHeadersNode;
struct InstallDataNode;

struct LiteralNode;
struct ArrayNode;
struct IdentifierNode;
struct AttributeNode;
struct CheckNode;
struct UnaryOpNode;
struct BinaryOpNode;
struct InterpolatedStringNode;

class ASTVisitor
{
public:
  virtual ~ASTVisitor() = default;

  virtual auto visit_project(ProjectNode&) -> void {}

  virtual auto visit_target(TargetNode&) -> void {}

  virtual auto visit_property(PropertyNode&) -> void {}

  virtual auto visit_native_block(NativeBlockNode&) -> void {}

  virtual auto visit_option(OptionNode&) -> void {}

  virtual auto visit_variable(VariableNode&) -> void {}

  virtual auto visit_message(MessageNode&) -> void {}

  virtual auto visit_conditional(ConditionalNode&) -> void {}

  virtual auto visit_dependency(DependencyNode&) -> void {}

  virtual auto visit_generate(GenerateNode&) -> void {}

  virtual auto visit_test(TestNode&) -> void {}

  virtual auto visit_subdir(SubdirNode&) -> void {}

  virtual auto visit_install_headers(InstallHeadersNode&) -> void {}

  virtual auto visit_install_data(InstallDataNode&) -> void {}

  virtual auto visit_literal(LiteralNode&) -> void {}

  virtual auto visit_array(ArrayNode&) -> void {}

  virtual auto visit_identifier(IdentifierNode&) -> void {}

  virtual auto visit_attribute(AttributeNode&) -> void {}

  virtual auto visit_check(CheckNode&) -> void {}

  virtual auto visit_unary_op(UnaryOpNode&) -> void {}

  virtual auto visit_binary_op(BinaryOpNode&) -> void {}

  virtual auto visit_interpolated_string(InterpolatedStringNode&) -> void {}
};

} // namespace Melon
