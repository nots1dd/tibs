#include <Melon/AST/RecursiveASTVisitor.hpp>

namespace Melon
{

auto RecursiveASTVisitor::visit_project(ProjectNode& node) -> void
{
  for (auto* statement : node.statements)
  {
    if (statement)
    {
      statement->accept(*this);
    }
  }
}

auto RecursiveASTVisitor::visit_target(TargetNode& node) -> void
{
  for (auto* statement : node.statements)
  {
    if (statement)
    {
      statement->accept(*this);
    }
  }
}

auto RecursiveASTVisitor::visit_property(PropertyNode& node) -> void
{
  if (node.value)
  {
    node.value->accept(*this);
  }
}

auto RecursiveASTVisitor::visit_option(OptionNode& node) -> void
{
  if (node.default_value)
  {
    node.default_value->accept(*this);
  }
}

auto RecursiveASTVisitor::visit_variable(VariableNode& node) -> void
{
  if (node.value)
  {
    node.value->accept(*this);
  }
}

auto RecursiveASTVisitor::visit_message(MessageNode& node) -> void
{
  if (node.value)
  {
    node.value->accept(*this);
  }
}

auto RecursiveASTVisitor::visit_conditional(ConditionalNode& node) -> void
{
  //
  // walk the condition first so passes that depend on identifier resolution
  // see it; skipping it used to let `if some_typo { ... }` through silently.
  //

  if (node.condition)
  {
    node.condition->accept(*this);
  }

  for (auto* statement : node.then_statements)
  {
    if (statement)
    {
      statement->accept(*this);
    }
  }

  for (auto* statement : node.else_statements)
  {
    if (statement)
    {
      statement->accept(*this);
    }
  }
}

auto RecursiveASTVisitor::visit_generate(GenerateNode& node) -> void
{
  if (node.inputs)
  {
    node.inputs->accept(*this);
  }

  if (node.outputs)
  {
    node.outputs->accept(*this);
  }

  if (node.command)
  {
    node.command->accept(*this);
  }
}

auto RecursiveASTVisitor::visit_test(TestNode& node) -> void
{
  if (node.run_target)
  {
    node.run_target->accept(*this);
  }

  if (node.args)
  {
    node.args->accept(*this);
  }
}

auto RecursiveASTVisitor::visit_install_headers(InstallHeadersNode& node) -> void
{
  if (node.files)
  {
    node.files->accept(*this);
  }
}

auto RecursiveASTVisitor::visit_install_data(InstallDataNode& node) -> void
{
  if (node.files)
  {
    node.files->accept(*this);
  }
}

auto RecursiveASTVisitor::visit_array(ArrayNode& node) -> void
{
  for (auto* element : node.elements)
  {
    if (element)
    {
      element->accept(*this);
    }
  }
}

auto RecursiveASTVisitor::visit_check(CheckNode& node) -> void
{
  if (node.argument)
  {
    node.argument->accept(*this);
  }
}

auto RecursiveASTVisitor::visit_unary_op(UnaryOpNode& node) -> void
{
  if (node.operand)
  {
    node.operand->accept(*this);
  }
}

auto RecursiveASTVisitor::visit_binary_op(BinaryOpNode& node) -> void
{
  if (node.left)
  {
    node.left->accept(*this);
  }

  if (node.right)
  {
    node.right->accept(*this);
  }
}

} // namespace Melon
