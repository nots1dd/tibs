#pragma once

#include <Melon/AST/ASTVisitor.hpp>

#include <Melon/AST/ArrayNode.hpp>
#include <Melon/AST/AttributeNode.hpp>
#include <Melon/AST/BinaryOpNode.hpp>
#include <Melon/AST/DeclarationNodes.hpp>
#include <Melon/AST/CheckNode.hpp>
#include <Melon/AST/DependencyNode.hpp>
#include <Melon/AST/GenerateNode.hpp>
#include <Melon/AST/IdentifierNode.hpp>
#include <Melon/AST/InstallNodes.hpp>
#include <Melon/AST/InterpolatedStringNode.hpp>
#include <Melon/AST/LiteralNode.hpp>
#include <Melon/AST/NativeBlockNode.hpp>
#include <Melon/AST/ProjectNode.hpp>
#include <Melon/AST/PropertyNode.hpp>
#include <Melon/AST/SubdirNode.hpp>
#include <Melon/AST/TargetNode.hpp>
#include <Melon/AST/TestNode.hpp>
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

  auto visit_dependency(DependencyNode&) -> void override {}

  auto visit_generate(GenerateNode& node) -> void override;

  auto visit_test(TestNode& node) -> void override;

  auto visit_subdir(SubdirNode&) -> void override {}

  auto visit_install_headers(InstallHeadersNode& node) -> void override;

  auto visit_install_data(InstallDataNode& node) -> void override;

  auto visit_array(ArrayNode& node) -> void override;

  auto visit_literal(LiteralNode&) -> void override {}

  auto visit_identifier(IdentifierNode&) -> void override {}

  auto visit_attribute(AttributeNode&) -> void override {}

  auto visit_check(CheckNode& node) -> void override;

  auto visit_unary_op(UnaryOpNode& node) -> void override;

  auto visit_binary_op(BinaryOpNode& node) -> void override;

  auto visit_interpolated_string(InterpolatedStringNode&) -> void override {}
};

} // namespace Melon
