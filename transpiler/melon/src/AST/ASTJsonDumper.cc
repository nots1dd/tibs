#include <Melon/AST/ASTJsonDumper.hpp>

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

namespace Melon
{

static auto span_to_json(const SourceSpan& span) -> nlohmann::json
{
  return {{"begin", {{"line", span.begin.line}, {"column", span.begin.column}}},
          {"end", {{"line", span.end.line}, {"column", span.end.column}}}};
}

auto ASTJsonDumper::dump(const TranslationUnit& unit) -> nlohmann::json
{
  nlohmann::json root;

  root["kind"] = "TranslationUnit";

  root["statements"] = nlohmann::json::array();

  for (const auto& statement : unit.statements)
  {
    statement->accept(*this);

    root["statements"].push_back(m_current);
  }

  return root;
}

void ASTJsonDumper::visit_project(ProjectNode& node)
{
  nlohmann::json json;

  json["kind"] = "Project";

  json["name"] = node.name.view();

  json["span"] = span_to_json(node.span);

  json["statements"] = nlohmann::json::array();

  for (auto* statement : node.statements)
  {
    statement->accept(*this);

    json["statements"].push_back(m_current);
  }

  m_current = std::move(json);
}

void ASTJsonDumper::visit_target(TargetNode& node)
{
  nlohmann::json json;

  json["kind"] = "Target";

  json["name"] = node.name.view();

  switch (node.type)
  {
    case TargetType::Executable:
      json["target_type"] = "Executable";
      break;

    case TargetType::StaticLibrary:
      json["target_type"] = "StaticLibrary";
      break;

    case TargetType::SharedLibrary:
      json["target_type"] = "SharedLibrary";
      break;

    case TargetType::Interface:
      json["target_type"] = "Interface";
      break;
  }

  json["span"] = span_to_json(node.span);

  json["statements"] = nlohmann::json::array();

  for (auto* statement : node.statements)
  {
    statement->accept(*this);

    json["statements"].push_back(m_current);
  }

  m_current = std::move(json);
}

void ASTJsonDumper::visit_property(PropertyNode& node)
{
  nlohmann::json json;

  json["kind"] = "Property";

  json["name"] = node.name.view();

  json["span"] = span_to_json(node.span);

  if (node.value)
  {
    node.value->accept(*this);

    json["value"] = m_current;
  }

  m_current = std::move(json);
}

void ASTJsonDumper::visit_native_block(NativeBlockNode& node)
{
  m_current = {

    {"kind", "NativeBlock"},

    {"backend", node.backend_tag.view()},

    {"code", node.code},

    {"span", span_to_json(node.span)}};
}

void ASTJsonDumper::visit_option(OptionNode& node)
{
  nlohmann::json json;

  json["kind"]        = "Option";
  json["name"]        = node.name.view();
  json["description"] = node.description;
  json["span"]        = span_to_json(node.span);

  switch (node.option_type)
  {
    case OptionType::Bool:
      json["option_type"] = "bool";
      break;
    case OptionType::Int:
      json["option_type"] = "int";
      break;
    case OptionType::String:
      json["option_type"] = "string";
      break;
    case OptionType::Choice:
      json["option_type"] = "choice";
      json["choices"]     = node.choices;
      break;
  }

  if (node.default_value)
  {
    node.default_value->accept(*this);
    json["default"] = m_current;
  }

  m_current = std::move(json);
}

void ASTJsonDumper::visit_variable(VariableNode& node)
{
  nlohmann::json json;

  json["kind"] = "Variable";
  json["name"] = node.name.view();
  json["span"] = span_to_json(node.span);

  if (node.value)
  {
    node.value->accept(*this);
    json["value"] = m_current;
  }

  m_current = std::move(json);
}

void ASTJsonDumper::visit_message(MessageNode& node)
{
  nlohmann::json json;

  json["kind"] = "Message";
  json["span"] = span_to_json(node.span);

  if (node.value)
  {
    node.value->accept(*this);
    json["value"] = m_current;
  }

  m_current = std::move(json);
}

void ASTJsonDumper::visit_conditional(ConditionalNode& node)
{
  nlohmann::json json;

  json["kind"] = "Conditional";
  json["span"] = span_to_json(node.span);

  if (node.condition)
  {
    node.condition->accept(*this);
    json["condition"] = m_current;
  }

  json["then"] = nlohmann::json::array();
  json["else"] = nlohmann::json::array();

  for (auto* statement : node.then_statements)
  {
    statement->accept(*this);
    json["then"].push_back(m_current);
  }

  for (auto* statement : node.else_statements)
  {
    statement->accept(*this);
    json["else"].push_back(m_current);
  }

  m_current = std::move(json);
}

void ASTJsonDumper::visit_dependency(DependencyNode& node)
{
  nlohmann::json json;

  json["kind"]     = "Dependency";
  json["name"]     = node.symbol_name.view();
  json["package"]  = node.package;
  json["required"] = node.required;
  json["span"]     = span_to_json(node.span);

  if (node.version_constraint)
  {
    json["version"] = *node.version_constraint;
  }

  if (!node.components.empty())
  {
    json["components"] = node.components;
  }

  if (!node.links.empty())
  {
    json["links"] = node.links;
  }

  if (node.fetch)
  {
    nlohmann::json fetch;

    if (!node.fetch->git.empty())
    {
      fetch["git"] = node.fetch->git;
    }
    if (!node.fetch->url.empty())
    {
      fetch["url"] = node.fetch->url;
    }
    if (!node.fetch->tag.empty())
    {
      fetch["tag"] = node.fetch->tag;
    }
    if (!node.fetch->hash.empty())
    {
      fetch["hash"] = node.fetch->hash;
    }

    json["fetch"] = std::move(fetch);
  }

  m_current = std::move(json);
}

void ASTJsonDumper::visit_generate(GenerateNode& node)
{
  nlohmann::json json;

  json["kind"] = "Generate";
  json["name"] = node.name.view();
  json["span"] = span_to_json(node.span);

  if (node.inputs)
  {
    node.inputs->accept(*this);
    json["inputs"] = m_current;
  }

  if (node.outputs)
  {
    node.outputs->accept(*this);
    json["outputs"] = m_current;
  }

  if (node.command)
  {
    node.command->accept(*this);
    json["command"] = m_current;
  }

  m_current = std::move(json);
}

void ASTJsonDumper::visit_test(TestNode& node)
{
  nlohmann::json json;

  json["kind"] = "Test";
  json["name"] = node.name.view();
  json["span"] = span_to_json(node.span);

  if (node.run_target)
  {
    node.run_target->accept(*this);
    json["run"] = m_current;
  }

  if (node.args)
  {
    node.args->accept(*this);
    json["args"] = m_current;
  }

  if (node.timeout)
  {
    json["timeout"] = *node.timeout;
  }

  m_current = std::move(json);
}

void ASTJsonDumper::visit_subdir(SubdirNode& node)
{
  m_current = {{"kind", "Subdir"}, {"path", node.path}, {"span", span_to_json(node.span)}};
}

void ASTJsonDumper::visit_install_headers(InstallHeadersNode& node)
{
  nlohmann::json json;

  json["kind"] = "InstallHeaders";
  json["span"] = span_to_json(node.span);

  if (node.files)
  {
    node.files->accept(*this);
    json["files"] = m_current;
  }

  m_current = std::move(json);
}

void ASTJsonDumper::visit_install_data(InstallDataNode& node)
{
  nlohmann::json json;

  json["kind"] = "InstallData";
  json["dir"]  = node.dir;
  json["span"] = span_to_json(node.span);

  if (node.files)
  {
    node.files->accept(*this);
    json["files"] = m_current;
  }

  m_current = std::move(json);
}

void ASTJsonDumper::visit_literal(LiteralNode& node)
{
  nlohmann::json json;

  json["kind"] = "Literal";

  json["literal_type"] = literal_type_name(node);

  json["value"] = literal_to_string(node);

  json["span"] = span_to_json(node.span);

  m_current = std::move(json);
}

void ASTJsonDumper::visit_array(ArrayNode& node)
{
  nlohmann::json json;

  json["kind"] = "Array";

  json["span"] = span_to_json(node.span);

  json["elements"] = nlohmann::json::array();

  for (auto* element : node.elements)
  {
    element->accept(*this);

    json["elements"].push_back(m_current);
  }

  m_current = std::move(json);
}

auto ASTJsonDumper::visit_identifier(IdentifierNode& node) -> void
{
  m_current = {

    {"kind", "Identifier"},

    {"name", node.name.view()},

    {"span", span_to_json(node.span)}};
}

auto ASTJsonDumper::visit_attribute(AttributeNode& node) -> void
{
  nlohmann::json parts = nlohmann::json::array();

  for (const auto& part : node.parts)
  {
    parts.push_back(part.view());
  }

  m_current = {

    {"kind", "Attribute"},

    {"parts", std::move(parts)},

    {"span", span_to_json(node.span)}};
}

auto ASTJsonDumper::visit_check(CheckNode& node) -> void
{
  nlohmann::json json;

  json["kind"]        = "Check";
  json["check_kind"]  = node.check_kind.view();
  json["span"]        = span_to_json(node.span);

  if (node.argument)
  {
    node.argument->accept(*this);
    json["argument"] = m_current;
  }

  m_current = std::move(json);
}

void ASTJsonDumper::visit_unary_op(UnaryOpNode& node)
{
  nlohmann::json json;

  json["kind"]     = "UnaryOp";
  json["operator"] = unary_operator_name(node.op);
  json["span"]     = span_to_json(node.span);

  if (node.operand)
  {
    node.operand->accept(*this);

    json["operand"] = m_current;
  }

  m_current = std::move(json);
}

void ASTJsonDumper::visit_binary_op(BinaryOpNode& node)
{
  nlohmann::json json;

  json["kind"]     = "BinaryOp";
  json["operator"] = binary_operator_name(node.op);
  json["span"]     = span_to_json(node.span);

  if (node.left)
  {
    node.left->accept(*this);

    json["left"] = m_current;
  }

  if (node.right)
  {
    node.right->accept(*this);

    json["right"] = m_current;
  }

  m_current = std::move(json);
}

void ASTJsonDumper::visit_interpolated_string(InterpolatedStringNode& node)
{
  nlohmann::json json;

  json["kind"]     = "InterpolatedString";
  json["span"]     = span_to_json(node.span);
  json["segments"] = nlohmann::json::array();

  for (const auto& segment : node.segments)
  {
    json["segments"].push_back({
      {"kind", segment.kind == StringSegmentKind::Literal ? "literal" : "interpolation"},
      {"text", segment.text},
    });
  }

  m_current = std::move(json);
}

} // namespace Melon
