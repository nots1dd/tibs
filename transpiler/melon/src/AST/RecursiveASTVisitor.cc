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
  // (BindingPass, sema validators) see it. The previous implementation
  // skipped this; the resulting bug was that `if some_typo { ... }` parsed
  // and lowered without ever raising a diagnostic.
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

auto RecursiveASTVisitor::visit_include(IncludeNode& node) -> void
{
  if (node.path)
  {
    node.path->accept(*this);
  }
}

auto RecursiveASTVisitor::visit_fetch_content(FetchContentNode& node) -> void
{
  for (auto* property : node.properties)
  {
    if (property)
    {
      property->accept(*this);
    }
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

auto RecursiveASTVisitor::visit_namespace(NamespaceNode& node) -> void
{
  for (auto* statement : node.statements)
  {
    if (statement)
    {
      statement->accept(*this);
    }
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
