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
#include <Melon/AST/UnaryOpNode.hpp>
#include <Melon/Sema/Passes/GraphLoweringPass.hpp>

#include <optional>

namespace Melon
{

namespace
{

//
// extract a string value from a property element. Plain string literals
// pass through verbatim; interpolated strings render to a CMake-substitutable
// `text${name}text` form so CMake handles the variable expansion at configure
// time. Non-string expressions return nullopt so the caller can skip them.
//

auto render_string(ExpressionNode* expression) -> std::optional<std::string>
{
  if (auto* literal = dynamic_cast<LiteralNode*>(expression))
  {
    if (!std::holds_alternative<std::string>(literal->value))
    {
      return std::nullopt;
    }

    return std::get<std::string>(literal->value);
  }

  if (auto* interpolated = dynamic_cast<InterpolatedStringNode*>(expression))
  {
    std::string result;

    for (const auto& segment : interpolated->segments)
    {
      if (segment.kind == StringSegmentKind::Interpolation)
      {
        result.append("${").append(segment.text).append("}");
      }
      else
      {
        result.append(segment.text);
      }
    }

    return result;
  }

  return std::nullopt;
}

} // namespace

GraphLoweringPass::GraphLoweringPass(GraphContext& context)

    : m_context(context)
{
}

auto GraphLoweringPass::run(TranslationUnit& unit) -> BuildGraph
{
  //
  // phase 1:
  // create all graph targets first
  //

  for (auto* statement : unit.statements)
  {
    if (!statement)
    {
      continue;
    }

    statement->accept(*this);

    auto* project = dynamic_cast<ProjectNode*>(statement);

    if (project)
    {
      lower_target_declarations(project->statements);
    }
    else
    {
      lower_target_declarations({statement});
    }
  }

  //
  // phase 2:
  // lower properties + dependencies
  //

  for (auto& [graph_target, ast_target] : m_ast_targets)
  {
    m_current_target = graph_target;

    for (auto* statement : ast_target->statements)
    {
      if (statement)
      {
        statement->accept(*this);
      }
    }
  }

  m_current_target = nullptr;

  return m_graph;
}

auto GraphLoweringPass::lower_target_declaration(TargetNode& node) -> void
{
  auto* target = m_context.make<BuildTarget>();

  target->id           = m_graph.targets.size();
  target->name         = node.name;
  target->backend_name = node.qualified_name;
  target->span         = node.span;
  target->type         = node.type;

  m_graph.targets.push_back(target);

  m_targets[&node]      = target;
  m_ast_targets[target] = &node;
}

auto GraphLoweringPass::lower_target_declarations(const StatementList& statements)

  -> void
{
  for (auto* statement : statements)
  {
    if (!statement)
    {
      continue;
    }

    if (auto* target = dynamic_cast<TargetNode*>(statement))
    {
      lower_target_declaration(*target);

      continue;
    }

    if (auto* project = dynamic_cast<ProjectNode*>(statement))
    {
      lower_target_declarations(project->statements);

      continue;
    }

    if (auto* ns = dynamic_cast<NamespaceNode*>(statement))
    {
      lower_target_declarations(ns->statements);
    }
  }
}

void GraphLoweringPass::visit_project(ProjectNode& node)
{
  m_graph.project_name = std::string(node.name.view());
  m_graph.directives   = lower_directives(node.statements);
}

auto GraphLoweringPass::collect_strings(
  PropertyNode& node, const std::function<void(std::string, SourceSpan)>& emit) -> void
{
  auto* array = dynamic_cast<ArrayNode*>(node.value);

  if (!array)
  {
    return;
  }

  for (auto* element : array->elements)
  {
    if (auto value = render_string(element))
    {
      emit(*std::move(value), element->span);
    }
  }
}

void GraphLoweringPass::visit_property(PropertyNode& node)
{
  if (!m_current_target)
  {
    return;
  }

  const auto name       = node.name.view();
  const auto visibility = node.visibility;

  auto* target = m_current_target;

  //
  // string-array properties accumulate across multiple declarations — this
  // matches CMake's target_sources / target_include_directories /
  // target_compile_definitions semantics and lets users split a property by
  // visibility:
  //   defines public  [ "EXPORTED" ]
  //   defines private [ "INTERNAL" ]
  // The prior `clear()` on sources/include_dirs/defines silently discarded
  // the earlier declaration; that was inconsistent with how compile_options
  // and link already behaved.
  //

  if (name == "sources")
  {
    collect_strings(node, [target](std::string value, SourceSpan span) -> void
                    { target->sources.push_back({.path = std::move(value), .span = span}); });

    return;
  }

  if (name == "include_dirs")
  {
    collect_strings(node, [target, visibility](std::string value, SourceSpan span) -> void {
      target->include_dirs.push_back(
        IncludeDirectory{.path = std::move(value), .visibility = visibility, .span = span});
    });

    return;
  }

  if (name == "defines")
  {
    collect_strings(node, [target, visibility](std::string value, SourceSpan span) -> void {
      target->defines.push_back(
        Define{.value = std::move(value), .visibility = visibility, .span = span});
    });

    return;
  }

  if (name == "compile_options")
  {
    collect_strings(node, [target, visibility](std::string value, SourceSpan span) -> void {
      target->compile_options.push_back(
        CompileOption{.value = std::move(value), .visibility = visibility, .span = span});
    });

    return;
  }

  if (name == "link")
  {
    collect_strings(node, [target, visibility](std::string value, SourceSpan span) -> void {
      target->link_libraries.push_back(
        LinkLibrary{.value = std::move(value), .visibility = visibility, .span = span});
    });

    return;
  }

  if (name == "aliases")
  {
    collect_strings(node, [target](std::string value, SourceSpan) -> void
                    { target->aliases.push_back(std::move(value)); });

    return;
  }

  //
  // depends takes identifier elements that must resolve to declared targets;
  // each element goes through target_declaration → BuildTarget lookup.
  //

  if (name == "depends")
  {
    auto* array = dynamic_cast<ArrayNode*>(node.value);

    if (!array)
    {
      return;
    }

    for (auto* element : array->elements)
    {
      auto* target_node = target_declaration(element);

      if (!target_node)
      {
        continue;
      }

      auto found = m_targets.find(target_node);

      if (found == m_targets.end())
      {
        continue;
      }

      target->dependencies.push_back(
        Dependency{.target = found->second, .visibility = visibility, .span = element->span});
    }

    return;
  }

  //
  // language-standard scalars (integer-valued, no visibility).
  //

  auto take_int = [&](std::optional<std::int64_t>& sink) -> void
  {
    auto* literal = dynamic_cast<LiteralNode*>(node.value);

    if (!literal || !std::holds_alternative<std::int64_t>(literal->value))
    {
      return;
    }

    sink = std::get<std::int64_t>(literal->value);
  };

  if (name == "cpp_standard")
  {
    take_int(target->cxx_standard);

    return;
  }

  if (name == "c_standard")
  {
    take_int(target->c_standard);

    return;
  }

  if (name == "fortran_standard")
  {
    take_int(target->fortran_standard);

    return;
  }
}

void GraphLoweringPass::visit_native_block(NativeBlockNode& node)
{
  if (!m_current_target)
  {
    BuildDirective directive;

    directive.kind  = BuildDirectiveKind::NativeBlock;
    directive.value = node.code;

    m_graph.directives.push_back(std::move(directive));

    return;
  }

  m_current_target->native_blocks.push_back(node.code);
}

void GraphLoweringPass::visit_option(OptionNode& node) { absorb_directive(&node); }

void GraphLoweringPass::visit_variable(VariableNode& node) { absorb_directive(&node); }

void GraphLoweringPass::visit_message(MessageNode& node) { absorb_directive(&node); }

void GraphLoweringPass::visit_conditional(ConditionalNode& node) { absorb_directive(&node); }

void GraphLoweringPass::visit_include(IncludeNode& node) { absorb_directive(&node); }

void GraphLoweringPass::visit_fetch_content(FetchContentNode& node) { absorb_directive(&node); }

void GraphLoweringPass::visit_package(PackageNode& node) { absorb_directive(&node); }

auto GraphLoweringPass::absorb_directive(StatementNode* statement) -> void
{
  auto directive = lower_directive(statement);

  if (!directive)
  {
    return;
  }

  if (statement)
  {
    directive->span = statement->span;
  }

  auto& sink = m_current_target ? m_current_target->directives : m_graph.directives;

  sink.push_back(std::move(*directive));
}

auto GraphLoweringPass::target_declaration(ExpressionNode* expression) -> TargetNode*
{
  if (auto* identifier = dynamic_cast<IdentifierNode*>(expression))
  {
    if (identifier->resolved_kind != SymbolKind::Target)
    {
      return nullptr;
    }

    return dynamic_cast<TargetNode*>(identifier->resolved_declaration);
  }

  if (auto* qualified = dynamic_cast<QualifiedIdentifierNode*>(expression))
  {
    if (qualified->resolved_kind != SymbolKind::Target)
    {
      return nullptr;
    }

    return dynamic_cast<TargetNode*>(qualified->resolved_declaration);
  }

  return nullptr;
}

auto GraphLoweringPass::lower_string_array(ArrayNode* array)

  -> std::vector<std::string>
{
  std::vector<std::string> result;

  for (auto* element : array->elements)
  {
    if (auto value = render_string(element))
    {
      result.push_back(*std::move(value));
    }
  }

  return result;
}

namespace
{

//
// CMake `if()` precedence, lowest binding first. Mirrors what cmake-language(7)
// documents so that wrapping `child.precedence < parent.precedence` in parens
// gives output that the CMake parser groups the same way Melon's parser did.
//

enum class CMakeIfPrecedence : int
{
  Or         = 0,
  And        = 1,
  Not        = 2,
  Comparison = 3,
  Atom       = 4,
};

auto precedence_for(ExpressionNode* expression) -> CMakeIfPrecedence
{
  if (auto* binary = dynamic_cast<BinaryOpNode*>(expression))
  {
    switch (binary->op)
    {
      case BinaryOperator::LogicalOr:
        return CMakeIfPrecedence::Or;
      case BinaryOperator::LogicalAnd:
        return CMakeIfPrecedence::And;
      case BinaryOperator::Equal:
      case BinaryOperator::NotEqual:
      case BinaryOperator::Less:
      case BinaryOperator::Greater:
      case BinaryOperator::LessEqual:
      case BinaryOperator::GreaterEqual:
        return CMakeIfPrecedence::Comparison;
    }
  }

  if (dynamic_cast<UnaryOpNode*>(expression))
  {
    return CMakeIfPrecedence::Not;
  }

  return CMakeIfPrecedence::Atom;
}

auto binary_operator_to_cmake(BinaryOperator op) -> const char*
{
  switch (op)
  {
    case BinaryOperator::Equal:
      return "STREQUAL";
    case BinaryOperator::Less:
      return "LESS";
    case BinaryOperator::Greater:
      return "GREATER";
    case BinaryOperator::LessEqual:
      return "LESS_EQUAL";
    case BinaryOperator::GreaterEqual:
      return "GREATER_EQUAL";
    case BinaryOperator::LogicalAnd:
      return "AND";
    case BinaryOperator::LogicalOr:
      return "OR";

    //
    // NotEqual is handled out-of-band: CMake has no STRNOTEQUAL, so `a != b`
    // lowers to `NOT (a STREQUAL b)` rather than a simple infix token.
    //
    case BinaryOperator::NotEqual:
      return "STREQUAL";
  }

  return "";
}

} // namespace

auto GraphLoweringPass::expression_to_string(ExpressionNode* expression) -> std::string
{
  if (!expression)
  {
    return {};
  }

  if (auto* literal = dynamic_cast<LiteralNode*>(expression))
  {
    if (std::holds_alternative<bool>(literal->value))
    {
      return std::get<bool>(literal->value) ? "ON" : "OFF";
    }

    return literal_to_string(*literal);
  }

  if (auto rendered = render_string(expression))
  {
    return *std::move(rendered);
  }

  if (auto* identifier = dynamic_cast<IdentifierNode*>(expression))
  {
    return std::string(identifier->name.view());
  }

  if (auto* qualified = dynamic_cast<QualifiedIdentifierNode*>(expression))
  {
    std::string result;

    for (size_t i = 0; i < qualified->parts.size(); ++i)
    {
      if (i != 0)
      {
        result += "::";
      }

      result += qualified->parts[i].view();
    }

    return result;
  }

  if (auto* unary = dynamic_cast<UnaryOpNode*>(expression))
  {
    auto inner = expression_to_string(unary->operand);

    //
    // wrap `NOT (...)` when the operand binds looser than NOT so CMake doesn't
    // re-parse `NOT a AND b` as `(NOT a) AND b` when we meant the opposite.
    //

    if (precedence_for(unary->operand) < CMakeIfPrecedence::Not)
    {
      inner = "(" + inner + ")";
    }

    return std::string("NOT ") + inner;
  }

  if (auto* binary = dynamic_cast<BinaryOpNode*>(expression))
  {
    const auto self_prec = precedence_for(binary);

    auto wrap_child = [this, self_prec](ExpressionNode* child) -> std::string
    {
      auto rendered = expression_to_string(child);

      if (precedence_for(child) < self_prec)
      {
        rendered = "(" + rendered + ")";
      }

      return rendered;
    };

    const auto left  = wrap_child(binary->left);
    const auto right = wrap_child(binary->right);

    //
    // `a != b` has no direct CMake token; emit it as `NOT (a STREQUAL b)` so
    // we still get a single boolean test the parent expression can compose.
    // The outer parens guarantee `NOT` only negates this comparison, never
    // anything to its right.
    //

    if (binary->op == BinaryOperator::NotEqual)
    {
      return "NOT (" + left + " STREQUAL " + right + ")";
    }

    return left + ' ' + binary_operator_to_cmake(binary->op) + ' ' + right;
  }

  return {};
}

auto GraphLoweringPass::lower_directive(StatementNode* statement) -> std::optional<BuildDirective>
{
  //
  // standards properties at project scope (no target context) become CMake
  // variables. Inside a target body the property is captured directly on the
  // BuildTarget by visit_property and never reaches this dispatcher.
  //

  if (!m_current_target)
  {
    if (auto* property = dynamic_cast<PropertyNode*>(statement))
    {
      const auto name = property->name.view();

      auto cmake_var = [&]() -> std::string_view
      {
        if (name == "cpp_standard")
        {
          return "CMAKE_CXX_STANDARD";
        }
        if (name == "c_standard")
        {
          return "CMAKE_C_STANDARD";
        }
        if (name == "fortran_standard")
        {
          return "CMAKE_Fortran_STANDARD";
        }
        return {};
      }();

      if (!cmake_var.empty())
      {
        BuildDirective directive;

        directive.kind  = BuildDirectiveKind::Variable;
        directive.name  = std::string(cmake_var);
        directive.value = expression_to_string(property->value);

        return directive;
      }
    }
  }

  //
  // string-list properties (compile_options / link / defines / include_dirs)
  // that appear inside a conditional at TARGET scope. Outside conditionals,
  // visit_property attaches these directly to BuildTarget and the backend
  // emits them in dedicated calls; here we lower to an inline TargetProperty
  // directive so the call sits inside the if/endif.
  //

  if (m_current_target)
  {
    if (auto* property = dynamic_cast<PropertyNode*>(statement))
    {
      const auto pname = property->name.view();

      auto cmake_command = [&]() -> std::string_view
      {
        if (pname == "compile_options")
        {
          return "target_compile_options";
        }
        if (pname == "link")
        {
          return "target_link_libraries";
        }
        if (pname == "defines")
        {
          return "target_compile_definitions";
        }
        if (pname == "include_dirs")
        {
          return "target_include_directories";
        }
        return {};
      }();

      if (!cmake_command.empty())
      {
        auto* array = dynamic_cast<ArrayNode*>(property->value);

        if (!array)
        {
          return std::nullopt;
        }

        BuildDirective directive;

        directive.kind        = BuildDirectiveKind::TargetProperty;
        directive.target_name = std::string(m_current_target->name.view());
        directive.value       = std::string(cmake_command);
        directive.visibility  = property->visibility;

        for (auto* element : array->elements)
        {
          if (auto rendered = render_string(element))
          {
            directive.string_values.push_back(*std::move(rendered));
          }
        }

        return directive;
      }
    }
  }

  if (auto* option = dynamic_cast<OptionNode*>(statement))
  {
    BuildDirective directive;

    directive.kind        = BuildDirectiveKind::Option;
    directive.name        = std::string(option->name.view());
    directive.value       = expression_to_string(option->default_value);
    directive.description = option->description;

    return directive;
  }

  if (auto* variable = dynamic_cast<VariableNode*>(statement))
  {
    BuildDirective directive;

    directive.kind  = BuildDirectiveKind::Variable;
    directive.name  = std::string(variable->name.view());
    directive.value = expression_to_string(variable->value);

    return directive;
  }

  if (auto* message = dynamic_cast<MessageNode*>(statement))
  {
    BuildDirective directive;

    directive.kind  = BuildDirectiveKind::Message;
    directive.value = expression_to_string(message->value);

    return directive;
  }

  if (auto* raw = dynamic_cast<NativeBlockNode*>(statement))
  {
    BuildDirective directive;

    directive.kind  = BuildDirectiveKind::NativeBlock;
    directive.value = raw->code;

    return directive;
  }

  if (auto* conditional = dynamic_cast<ConditionalNode*>(statement))
  {
    BuildDirective directive;

    directive.kind            = BuildDirectiveKind::Conditional;
    directive.value           = expression_to_string(conditional->condition);
    directive.then_directives = lower_directives(conditional->then_statements);
    directive.else_directives = lower_directives(conditional->else_statements);

    return directive;
  }

  if (auto* include = dynamic_cast<IncludeNode*>(statement))
  {
    BuildDirective directive;

    directive.kind  = BuildDirectiveKind::Include;
    directive.value = expression_to_string(include->path);

    return directive;
  }

  if (auto* fetch = dynamic_cast<FetchContentNode*>(statement))
  {
    BuildDirective directive;

    directive.kind = BuildDirectiveKind::FetchContent;
    directive.name = std::string(fetch->name.view());

    for (auto* property : fetch->properties)
    {
      if (!property)
      {
        continue;
      }

      directive.arguments.push_back(
        {.key = std::string(property->name.view()), .value = expression_to_string(property->value)});
    }

    return directive;
  }

  if (auto* package = dynamic_cast<PackageNode*>(statement))
  {
    BuildDirective directive;

    directive.kind = BuildDirectiveKind::Package;
    directive.name = std::string(package->name.view());

    return directive;
  }

  return std::nullopt;
}

auto GraphLoweringPass::lower_directives(const StatementList& statements)
  -> std::vector<BuildDirective>
{
  std::vector<BuildDirective> directives;

  for (auto* statement : statements)
  {
    auto directive = lower_directive(statement);

    if (directive)
    {
      //
      // populate the originating-source span uniformly here rather than in
      // every per-statement branch of lower_directive. Backends use this for
      // attribution when they cannot fully express a construct.
      //

      if (statement)
      {
        directive->span = statement->span;
      }

      directives.push_back(std::move(*directive));
    }
  }

  return directives;
}

} // namespace Melon
