#pragma once

#include <Melon/AST/ASTVisitor.hpp>

#include <Melon/AST/ArrayNode.hpp>
#include <Melon/AST/BinaryOpNode.hpp>
#include <Melon/AST/BuildDirectiveNodes.hpp>
#include <Melon/AST/IdentifierNode.hpp>
#include <Melon/AST/InterpolatedStringNode.hpp>
#include <Melon/AST/LiteralNode.hpp>
#include <Melon/AST/NamespaceNode.hpp>
#include <Melon/AST/NativeBlockNode.hpp>
#include <Melon/AST/PackageNode.hpp>
#include <Melon/AST/ProjectNode.hpp>
#include <Melon/AST/PropertyNode.hpp>
#include <Melon/AST/QualifiedIdentifierNode.hpp>
#include <Melon/AST/TargetNode.hpp>
#include <Melon/AST/UnaryOpNode.hpp>

namespace Melon
{

class RecursiveASTVisitor : public ASTVisitor
{
public:
  virtual ~RecursiveASTVisitor() = default;

  auto visit_project(ProjectNode& node) -> void override;

  auto visit_target(TargetNode& node) -> void override;

  auto visit_property(PropertyNode& node) -> void override;

  auto visit_native_block(NativeBlockNode&) -> void override {}

  auto visit_option(OptionNode& node) -> void override;

  auto visit_variable(VariableNode& node) -> void override;

  auto visit_message(MessageNode& node) -> void override;

  auto visit_conditional(ConditionalNode& node) -> void override;

  auto visit_include(IncludeNode& node) -> void override;

  auto visit_fetch_content(FetchContentNode& node) -> void override;

  auto visit_array(ArrayNode& node) -> void override;

  auto visit_namespace(NamespaceNode&) -> void override;

  auto visit_literal(LiteralNode&) -> void override {}

  auto visit_identifier(IdentifierNode&) -> void override {}

  auto visit_qualified_identifier(QualifiedIdentifierNode&) -> void override {}

  auto visit_unary_op(UnaryOpNode& node) -> void override;

  auto visit_binary_op(BinaryOpNode& node) -> void override;

  auto visit_interpolated_string(InterpolatedStringNode&) -> void override {}

  auto visit_package(PackageNode&) -> void override {}
};

} // namespace Melon
