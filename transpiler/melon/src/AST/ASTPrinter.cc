#include <Melon/AST/ASTPrinter.hpp>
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
#include <Melon/AST/LiteralUtils.hpp>
#include <Melon/AST/NativeBlockNode.hpp>
#include <Melon/AST/ProjectNode.hpp>
#include <Melon/AST/PropertyNode.hpp>
#include <Melon/AST/SubdirNode.hpp>
#include <Melon/AST/TargetNode.hpp>
#include <Melon/AST/TestNode.hpp>
#include <Melon/AST/TranslationUnit.hpp>
#include <Melon/AST/UnaryOpNode.hpp>
#include <sstream>

namespace Melon
{

ASTPrinter::ASTPrinter(std::ostream& stream)

    : m_stream(stream)
{
}

void ASTPrinter::indent()
{
  for (size_t i = 0; i < m_indent; ++i)
  {
    m_stream << "  ";
  }
}

void ASTPrinter::print(const TranslationUnit& unit)
{
  for (const auto& statement : unit.statements)
  {
    statement->accept(*this);
  }
}

void ASTPrinter::visit_project(ProjectNode& node)
{
  indent();

  m_stream << "Project(\"" << node.name.c_str() << "\")\n";

  ++m_indent;

  for (const auto& statement : node.statements)
  {
    statement->accept(*this);
  }

  --m_indent;
}

void ASTPrinter::visit_target(TargetNode& node)
{
  indent();

  m_stream << "Target(\"" << node.name.c_str() << "\")\n";

  ++m_indent;

  for (const auto& statement : node.statements)
  {
    statement->accept(*this);
  }

  --m_indent;
}

void ASTPrinter::visit_property(PropertyNode& node)
{
  indent();

  m_stream << "Property(\"" << node.name.c_str() << "\")\n";

  ++m_indent;

  if (node.value)
  {
    node.value->accept(*this);
  }

  --m_indent;
}

void ASTPrinter::visit_native_block(NativeBlockNode& node)
{
  indent();

  m_stream << "NativeBlock(tag=" << node.backend_tag.view() << ", \"" << node.code << "\")\n";
}

void ASTPrinter::visit_option(OptionNode& node)
{
  indent();

  const char* type = "bool";

  switch (node.option_type)
  {
    case OptionType::Bool:
      type = "bool";
      break;
    case OptionType::Int:
      type = "int";
      break;
    case OptionType::String:
      type = "string";
      break;
    case OptionType::Choice:
      type = "choice";
      break;
  }

  m_stream << "Option(\"" << node.name.view() << "\" : " << type << ")\n";
}

void ASTPrinter::visit_variable(VariableNode& node)
{
  indent();
  m_stream << "Variable(\"" << node.name.view() << "\")\n";
}

void ASTPrinter::visit_message(MessageNode&)
{
  indent();
  m_stream << "Message\n";
}

void ASTPrinter::visit_conditional(ConditionalNode& node)
{
  indent();
  m_stream << "Conditional\n";

  ++m_indent;

  if (node.condition)
  {
    node.condition->accept(*this);
  }

  for (auto* statement : node.then_statements)
  {
    statement->accept(*this);
  }

  for (auto* statement : node.else_statements)
  {
    statement->accept(*this);
  }

  --m_indent;
}

void ASTPrinter::visit_dependency(DependencyNode& node)
{
  indent();
  m_stream << "Dependency(\"" << node.package << "\"";
  if (node.fetch)
  {
    m_stream << " fetch";
  }
  m_stream << ")\n";
}

void ASTPrinter::visit_generate(GenerateNode& node)
{
  indent();
  m_stream << "Generate(" << node.name.view() << ")\n";

  ++m_indent;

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

  --m_indent;
}

void ASTPrinter::visit_test(TestNode& node)
{
  indent();
  m_stream << "Test(\"" << node.name.view() << "\")\n";

  ++m_indent;

  if (node.run_target)
  {
    node.run_target->accept(*this);
  }

  if (node.args)
  {
    node.args->accept(*this);
  }

  --m_indent;
}

void ASTPrinter::visit_subdir(SubdirNode& node)
{
  indent();
  m_stream << "Subdir(\"" << node.path << "\")\n";
}

void ASTPrinter::visit_install_headers(InstallHeadersNode& node)
{
  indent();
  m_stream << "InstallHeaders\n";

  ++m_indent;

  if (node.files)
  {
    node.files->accept(*this);
  }

  --m_indent;
}

void ASTPrinter::visit_install_data(InstallDataNode& node)
{
  indent();
  m_stream << "InstallData(dir=\"" << node.dir << "\")\n";

  ++m_indent;

  if (node.files)
  {
    node.files->accept(*this);
  }

  --m_indent;
}

void ASTPrinter::visit_literal(LiteralNode& node)
{
  indent();

  m_stream << literal_type_name(node) << "(\"" << literal_to_string(node) << "\")\n";
}

void ASTPrinter::visit_array(ArrayNode& node)
{
  indent();

  m_stream << "Array\n";

  ++m_indent;

  for (const auto& element : node.elements)
  {
    element->accept(*this);
  }

  --m_indent;
}

void ASTPrinter::visit_identifier(IdentifierNode& node)
{
  indent();

  m_stream << "Identifier(\"" << node.name.view() << "\")\n";
}

void ASTPrinter::visit_attribute(AttributeNode& node)
{
  indent();

  m_stream << "Attribute(\"";

  for (size_t i = 0; i < node.parts.size(); ++i)
  {
    if (i != 0)
    {
      m_stream << ".";
    }

    m_stream << node.parts[i].view();
  }

  m_stream << "\")\n";
}

void ASTPrinter::visit_check(CheckNode& node)
{
  indent();

  m_stream << "Check(" << node.check_kind.view() << ")\n";

  ++m_indent;

  if (node.argument)
  {
    node.argument->accept(*this);
  }

  --m_indent;
}

void ASTPrinter::visit_unary_op(UnaryOpNode& node)
{
  indent();

  m_stream << "UnaryOp(\"" << unary_operator_name(node.op) << "\")\n";

  ++m_indent;

  if (node.operand)
  {
    node.operand->accept(*this);
  }

  --m_indent;
}

void ASTPrinter::visit_binary_op(BinaryOpNode& node)
{
  indent();

  m_stream << "BinaryOp(\"" << binary_operator_name(node.op) << "\")\n";

  ++m_indent;

  if (node.left)
  {
    node.left->accept(*this);
  }

  if (node.right)
  {
    node.right->accept(*this);
  }

  --m_indent;
}

void ASTPrinter::visit_interpolated_string(InterpolatedStringNode& node)
{
  indent();

  m_stream << "InterpolatedString\n";

  ++m_indent;

  for (const auto& segment : node.segments)
  {
    indent();

    if (segment.kind == StringSegmentKind::Literal)
    {
      m_stream << "Literal(\"" << segment.text << "\")\n";
    }
    else
    {
      m_stream << "Interpolation(\"" << segment.text << "\")\n";
    }
  }

  --m_indent;
}

auto ASTPrinter::to_string(const TranslationUnit& unit) -> std::string
{
  std::stringstream stream;

  ASTPrinter printer(stream);

  printer.print(unit);

  return stream.str();
}

} // namespace Melon
