#include <Melon/AST/ASTJsonDumper.hpp>

#include <Melon/AST/ArrayNode.hpp>
#include <Melon/AST/BinaryOpNode.hpp>
#include <Melon/AST/BuildDirectiveNodes.hpp>
#include <Melon/AST/IdentifierNode.hpp>
#include <Melon/AST/InterpolatedStringNode.hpp>
#include <Melon/AST/LiteralNode.hpp>
#include <Melon/AST/LiteralUtils.hpp>
#include <Melon/AST/NamespaceNode.hpp>
#include <Melon/AST/NativeBlockNode.hpp>
#include <Melon/AST/PackageNode.hpp>
#include <Melon/AST/ProjectNode.hpp>
#include <Melon/AST/PropertyNode.hpp>
#include <Melon/AST/QualifiedIdentifierNode.hpp>
#include <Melon/AST/TargetNode.hpp>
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

  for (const auto& statement : node.statements)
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

  for (const auto& statement : node.statements)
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

    {"code", node.code},

    {"span", span_to_json(node.span)}};
}

void ASTJsonDumper::visit_option(OptionNode& node)
{
  m_current = {{"kind", "Option"},
               {"name", node.name.view()},
               {"description", node.description},
               {"span", span_to_json(node.span)}};
}

void ASTJsonDumper::visit_variable(VariableNode& node)
{
  m_current = {{"kind", "Variable"}, {"name", node.name.view()}, {"span", span_to_json(node.span)}};
}

void ASTJsonDumper::visit_message(MessageNode& node)
{
  m_current = {{"kind", "Message"}, {"span", span_to_json(node.span)}};
}

void ASTJsonDumper::visit_conditional(ConditionalNode& node)
{
  nlohmann::json json;

  json["kind"] = "Conditional";
  json["span"] = span_to_json(node.span);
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

void ASTJsonDumper::visit_include(IncludeNode& node)
{
  nlohmann::json json;

  json["kind"] = "Include";
  json["span"] = span_to_json(node.span);

  if (node.path)
  {
    node.path->accept(*this);
    json["path"] = m_current;
  }

  m_current = std::move(json);
}

void ASTJsonDumper::visit_fetch_content(FetchContentNode& node)
{
  nlohmann::json json;

  json["kind"]       = "FetchContent";
  json["name"]       = node.name.view();
  json["span"]       = span_to_json(node.span);
  json["properties"] = nlohmann::json::array();

  for (auto* property : node.properties)
  {
    if (!property)
    {
      continue;
    }

    property->accept(*this);
    json["properties"].push_back(m_current);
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

  for (const auto& element : node.elements)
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

    {"name", node.name.view()}};
}

auto ASTJsonDumper::visit_qualified_identifier(QualifiedIdentifierNode& node) -> void
{
  nlohmann::json parts = nlohmann::json::array();

  for (const auto& part : node.parts)
  {
    parts.push_back(part.view());
  }

  m_current = {

    {"kind", "QualifiedIdentifier"},

    {"parts", std::move(parts)},

    {"span", span_to_json(node.span)}};
}

auto ASTJsonDumper::visit_namespace(NamespaceNode& node) -> void
{
  nlohmann::json json;

  json["kind"] = "Namespace";

  json["name"] = node.name.view();

  json["span"] = span_to_json(node.span);

  json["statements"] = nlohmann::json::array();

  for (const auto& statement : node.statements)
  {
    statement->accept(*this);

    json["statements"].push_back(m_current);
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

void ASTJsonDumper::visit_package(PackageNode& node)
{
  m_current = {{"kind", "Package"}, {"name", node.name.view()}, {"span", span_to_json(node.span)}};
}

} // namespace Melon
