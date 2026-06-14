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
struct IncludeNode;
struct FetchContentNode;

struct LiteralNode;
struct ArrayNode;
struct IdentifierNode;
struct QualifiedIdentifierNode;
struct NamespaceNode;
struct UnaryOpNode;
struct BinaryOpNode;
struct InterpolatedStringNode;
struct PackageNode;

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

  virtual auto visit_include(IncludeNode&) -> void {}

  virtual auto visit_fetch_content(FetchContentNode&) -> void {}

  virtual auto visit_literal(LiteralNode&) -> void {}

  virtual auto visit_array(ArrayNode&) -> void {}

  virtual auto visit_identifier(IdentifierNode&) -> void {}

  virtual auto visit_qualified_identifier(QualifiedIdentifierNode&) -> void {}

  virtual auto visit_namespace(NamespaceNode&) -> void {}

  virtual auto visit_unary_op(UnaryOpNode&) -> void {}

  virtual auto visit_binary_op(BinaryOpNode&) -> void {}

  virtual auto visit_interpolated_string(InterpolatedStringNode&) -> void {}

  virtual auto visit_package(PackageNode&) -> void {}
};

} // namespace Melon
