#pragma once

#include <string>

#include <Melon/AST/ASTVisitor.hpp>
#include <Melon/AST/ExpressionNode.hpp>
#include <Melon/AST/PropertyNode.hpp>
#include <Melon/AST/StatementNode.hpp>
#include <Melon/Support/InternedString.hpp>

namespace Melon
{

struct OptionNode final : StatementNode
{
  InternedString name;

  ExpressionNode* default_value = nullptr;

  std::string description;

  OptionNode() : StatementNode(ASTNodeKind::Option) {}

  void accept(ASTVisitor& visitor) override { visitor.visit_option(*this); }
};

struct VariableNode final : StatementNode
{
  InternedString name;

  ExpressionNode* value = nullptr;

  VariableNode() : StatementNode(ASTNodeKind::Variable) {}

  void accept(ASTVisitor& visitor) override { visitor.visit_variable(*this); }
};

struct MessageNode final : StatementNode
{
  ExpressionNode* value = nullptr;

  MessageNode() : StatementNode(ASTNodeKind::Message) {}

  void accept(ASTVisitor& visitor) override { visitor.visit_message(*this); }
};

struct ConditionalNode final : StatementNode
{
  ExpressionNode* condition = nullptr;

  StatementList then_statements;

  StatementList else_statements;

  ConditionalNode() : StatementNode(ASTNodeKind::Conditional) {}

  void accept(ASTVisitor& visitor) override { visitor.visit_conditional(*this); }
};

struct IncludeNode final : StatementNode
{
  ExpressionNode* path = nullptr;

  IncludeNode() : StatementNode(ASTNodeKind::Include) {}

  void accept(ASTVisitor& visitor) override { visitor.visit_include(*this); }
};

struct FetchContentNode final : StatementNode
{
  InternedString name;

  NodeList<PropertyNode> properties;

  FetchContentNode() : StatementNode(ASTNodeKind::FetchContent) {}

  void accept(ASTVisitor& visitor) override { visitor.visit_fetch_content(*this); }
};

} // namespace Melon
