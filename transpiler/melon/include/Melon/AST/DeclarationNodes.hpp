#pragma once

#include <string>
#include <vector>

#include <Melon/AST/ASTVisitor.hpp>
#include <Melon/AST/ExpressionNode.hpp>
#include <Melon/AST/PropertyNode.hpp>
#include <Melon/AST/StatementNode.hpp>
#include <Melon/Support/InternedString.hpp>

namespace Melon
{

enum class OptionType
{
  Bool,
  Int,
  String,
  Choice,
};

struct OptionNode final : StatementNode
{
  InternedString name;

  OptionType option_type = OptionType::Bool;

  //
  // valid values for Choice options; empty for every other type.
  //

  std::vector<std::string> choices;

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

} // namespace Melon
