#include <Melon/Sema/Passes/GraphLoweringPass.hpp>

#include <functional>

#include <Melon/AST/ArrayNode.hpp>
#include <Melon/AST/AttributeNode.hpp>
#include <Melon/AST/BinaryOpNode.hpp>
#include <Melon/AST/DeclarationNodes.hpp>
#include <Melon/AST/DependencyNode.hpp>
#include <Melon/AST/GenerateNode.hpp>
#include <Melon/AST/IdentifierNode.hpp>
#include <Melon/AST/InstallNodes.hpp>
#include <Melon/AST/LiteralNode.hpp>
#include <Melon/AST/NativeBlockNode.hpp>
#include <Melon/AST/ProjectNode.hpp>
#include <Melon/AST/PropertyNode.hpp>
#include <Melon/AST/SubdirNode.hpp>
#include <Melon/AST/TargetNode.hpp>
#include <Melon/AST/TestNode.hpp>
#include <Melon/Diagnostics/DiagnosticBuilder.hpp>

namespace Melon
{

GraphLoweringPass::GraphLoweringPass(GraphContext& context, ConfigContext& config,
                                     std::vector<Diagnostic>& diagnostics)

    : m_context(context), m_config(config), m_evaluator(config, diagnostics),
      m_diagnostics(diagnostics)
{
}

auto GraphLoweringPass::emit_error(DiagnosticCode code, SourceSpan span,
                                   const std::string& message, const std::string& help) -> void
{
  auto builder = DiagnosticBuilder(DiagnosticSeverity::Error, code).primary(span, message);

  if (!help.empty())
  {
    builder.help(help);
  }

  m_diagnostics.push_back(builder.build());
}

auto GraphLoweringPass::prescan_languages(const TranslationUnit& root) -> std::vector<std::string>
{
  //
  // languages is declarative metadata: it must appear unconditionally in the
  // project block, and the toolchain is configured from it before any check
  // or compiler.* attribute can evaluate.
  //

  for (auto* statement : root.statements)
  {
    auto* project = dynamic_cast<ProjectNode*>(statement);

    if (!project)
    {
      continue;
    }

    for (auto* inner : project->statements)
    {
      auto* property = dynamic_cast<PropertyNode*>(inner);

      if (!property || property->name.view() != "languages")
      {
        continue;
      }

      auto* array = dynamic_cast<ArrayNode*>(property->value);

      if (!array)
      {
        continue;
      }

      std::vector<std::string> languages;

      for (auto* element : array->elements)
      {
        if (auto* identifier = dynamic_cast<IdentifierNode*>(element))
        {
          languages.push_back(std::string(identifier->name.view()));
        }
      }

      return languages;
    }
  }

  return {};
}

auto GraphLoweringPass::run(const std::vector<Unit>& units) -> BuildGraph
{
  m_units        = &units;
  m_current_unit = 0;
  m_current_dir  = units.front().dir;

  m_graph.root_dir = units.front().dir;

  //
  // toolchain configuration precedes evaluation so check probes and
  // compiler.* attributes resolve from the start.
  //

  m_graph.languages = prescan_languages(*units.front().unit);

  m_config.probes().configure(m_config.compiler_override, m_graph.languages);

  walk(units.front().unit->statements);

  wire_pending();

  apply_project_defaults();

  m_config.finish_overrides(m_diagnostics);

  return std::move(m_graph);
}

void GraphLoweringPass::walk(const StatementList& statements)
{
  for (auto* statement : statements)
  {
    if (statement)
    {
      statement->accept(*this);
    }
  }
}

void GraphLoweringPass::visit_project(ProjectNode& node)
{
  m_graph.project_name   = std::string(node.name.view());
  m_config.project_name  = m_graph.project_name;

  walk(node.statements);
}

void GraphLoweringPass::visit_target(TargetNode& node)
{
  auto* target = m_context.make<BuildTarget>();

  target->id           = m_graph.targets.size();
  target->name         = node.name;
  target->backend_name = std::string(node.name.view());
  target->span         = node.span;
  target->type         = node.type;
  target->root_dir     = m_current_dir;

  m_graph.targets.push_back(target);

  m_target_by_name[std::string(node.name.view())] = target;

  auto* previous = m_current_target;

  m_current_target = target;

  walk(node.statements);

  m_current_target = previous;
}

void GraphLoweringPass::lower_project_property(PropertyNode& node)
{
  const auto name = std::string(node.name.view());

  if (name == "version")
  {
    if (auto value = m_evaluator.eval_string(node.value))
    {
      m_graph.project_version  = *value;
      m_config.project_version = *value;
    }

    return;
  }

  if (name == "languages")
  {
    //
    // consumed by prescan_languages before evaluation began
    //

    return;
  }

  auto take_int = [&](std::optional<std::int64_t>& sink)
  {
    auto value = m_evaluator.eval(node.value);

    if (value && std::holds_alternative<std::int64_t>(*value))
    {
      sink = std::get<std::int64_t>(*value);
    }
  };

  if (name == "cpp_std")
  {
    take_int(m_graph.default_cpp_std);

    return;
  }

  if (name == "c_std")
  {
    take_int(m_graph.default_c_std);

    return;
  }

  if (name == "fortran_std")
  {
    take_int(m_graph.default_fortran_std);

    return;
  }

  if (name == "pic")
  {
    if (auto value = m_evaluator.eval_condition(node.value))
    {
      m_graph.default_pic = *value;
    }

    return;
  }
}

void GraphLoweringPass::visit_property(PropertyNode& node)
{
  if (!m_current_target)
  {
    lower_project_property(node);

    return;
  }

  lower_target_property(node);
}

void GraphLoweringPass::lower_target_property(PropertyNode& node)
{
  const auto name       = std::string(node.name.view());
  const auto visibility = node.visibility;

  auto* target = m_current_target;

  auto collect = [&](const std::function<void(std::string, SourceSpan)>& emit)
  {
    auto values = m_evaluator.eval(node.value);

    if (!values)
    {
      return;
    }

    if (const auto* array = std::get_if<std::vector<std::string>>(&*values))
    {
      for (const auto& value : *array)
      {
        emit(value, node.value->span);
      }

      return;
    }

    emit(value_render(*values), node.value->span);
  };

  if (name == "sources")
  {
    collect(
      [&](std::string value, SourceSpan span)
      {
        SourceFile source{.path = std::filesystem::path(value), .span = span};

        //
        // sources produced by a generate block get their edge wired and skip
        // filesystem validation (the file does not exist yet).
        //

        if (const auto found = m_generate_outputs.find(value);
            found != m_generate_outputs.end())
        {
          source.generated = true;

          //
          // one edge per rule per target, regardless of how many outputs the
          // target consumes
          //

          const auto* rule = found->second;

          if (std::ranges::find(target->generate_edges, rule) == target->generate_edges.end())
          {
            target->generate_edges.push_back(rule);
          }
        }

        target->sources.push_back(std::move(source));
      });

    return;
  }

  if (name == "include_dirs")
  {
    collect(
      [&](std::string value, SourceSpan span)
      {
        target->include_dirs.push_back(IncludeDirectory{
          .path = std::filesystem::path(value), .visibility = visibility, .span = span});
      });

    return;
  }

  if (name == "defines")
  {
    collect(
      [&](std::string value, SourceSpan span)
      {
        target->defines.push_back(
          Define{.value = std::move(value), .visibility = visibility, .span = span});
      });

    return;
  }

  if (name == "compile_options")
  {
    collect(
      [&](std::string value, SourceSpan span)
      {
        target->compile_options.push_back(
          CompileOption{.value = std::move(value), .visibility = visibility, .span = span});
      });

    return;
  }

  if (name == "link_options")
  {
    collect(
      [&](std::string value, SourceSpan span)
      {
        target->link_options.push_back(
          LinkLibrary{.value = std::move(value), .visibility = visibility, .span = span});
      });

    return;
  }

  if (name == "aliases")
  {
    collect([&](std::string value, SourceSpan) { target->aliases.push_back(std::move(value)); });

    return;
  }

  if (name == "deps")
  {
    lower_deps(node);

    return;
  }

  auto take_int = [&](std::optional<std::int64_t>& sink)
  {
    auto value = m_evaluator.eval(node.value);

    if (value && std::holds_alternative<std::int64_t>(*value))
    {
      sink = std::get<std::int64_t>(*value);
    }
  };

  if (name == "cpp_std")
  {
    take_int(target->cxx_standard);

    return;
  }

  if (name == "c_std")
  {
    take_int(target->c_standard);

    return;
  }

  if (name == "fortran_std")
  {
    take_int(target->fortran_standard);

    return;
  }

  if (name == "pic")
  {
    if (auto value = m_evaluator.eval_condition(node.value))
    {
      target->pic = *value;
    }

    return;
  }

  if (name == "output_name")
  {
    if (auto value = m_evaluator.eval_string(node.value))
    {
      target->output_name = *value;
    }

    return;
  }

  if (name == "install")
  {
    if (auto value = m_evaluator.eval_condition(node.value))
    {
      target->install = *value;
    }

    return;
  }
}

void GraphLoweringPass::lower_deps(PropertyNode& node)
{
  auto* array = dynamic_cast<ArrayNode*>(node.value);

  if (!array)
  {
    return;
  }

  auto* target = m_current_target;

  for (auto* element : array->elements)
  {
    //
    // identifiers wire targets or declared dependencies after the walk, so
    // forward references and conditionally-declared targets resolve against
    // the final shell set.
    //

    if (auto* identifier = dynamic_cast<IdentifierNode*>(element))
    {
      m_pending_deps.push_back(PendingDep{.consumer   = target,
                                          .name       = identifier->name,
                                          .visibility = node.visibility,
                                          .span       = element->span});

      continue;
    }

    //
    // everything else (string literals, interpolated strings) is a raw
    // system library name.
    //

    if (auto value = m_evaluator.eval_string(element))
    {
      target->link_libraries.push_back(
        LinkLibrary{.value = *std::move(value), .visibility = node.visibility, .span = element->span});
    }
  }
}

void GraphLoweringPass::visit_native_block(NativeBlockNode& node)
{
  RawBlock block{.backend_tag = std::string(node.backend_tag.view()),
                 .code        = node.code,
                 .span        = node.span};

  if (m_current_target)
  {
    m_current_target->native_blocks.push_back(std::move(block));

    return;
  }

  m_graph.raw_blocks.push_back(std::move(block));
}

void GraphLoweringPass::visit_option(OptionNode& node)
{
  auto value = m_evaluator.eval(node.default_value);

  if (!value)
  {
    return;
  }

  ConfigContext::OptionDecl decl;

  decl.type        = node.option_type;
  decl.choices     = node.choices;
  decl.value       = *std::move(value);
  decl.description = node.description;

  m_config.declare_option(std::string(node.name.view()), std::move(decl), node.span,
                          m_diagnostics);
}

void GraphLoweringPass::visit_variable(VariableNode& node)
{
  auto value = m_evaluator.eval(node.value);

  if (!value)
  {
    return;
  }

  m_config.set_variable(std::string(node.name.view()), *std::move(value), node.span,
                        m_diagnostics);
}

void GraphLoweringPass::visit_message(MessageNode& node)
{
  if (auto value = m_evaluator.eval_string(node.value))
  {
    m_graph.messages.push_back(*std::move(value));
  }
}

void GraphLoweringPass::visit_conditional(ConditionalNode& node)
{
  auto condition = m_evaluator.eval_condition(node.condition);

  if (!condition)
  {
    return;
  }

  //
  // resolve mode: only the taken branch lowers. The other branch is dead
  // source, on every backend.
  //

  if (*condition)
  {
    walk(node.then_statements);
  }
  else
  {
    walk(node.else_statements);
  }
}

void GraphLoweringPass::resolve_dependency_node(DependencyNode& node)
{
  auto* dependency  = m_context.make<ExternalDependency>();

  dependency->name               = std::string(node.symbol_name.view());
  dependency->package            = node.package;
  dependency->required           = node.required;
  dependency->version_constraint = node.version_constraint;
  dependency->components         = node.components;
  dependency->links              = node.links;
  dependency->span               = node.span;

  if (node.fetch)
  {
    dependency->fetched    = true;
    dependency->fetch_git  = node.fetch->git;
    dependency->fetch_url  = node.fetch->url;
    dependency->fetch_tag  = node.fetch->tag;
    dependency->fetch_hash = node.fetch->hash;

    if (!dependency->fetch_git.empty())
    {
      //
      // fetched sources live under <project-root>/.melon/deps/<name>
      //

      const auto dest = m_units->front().dir / ".melon" / "deps" / dependency->name;

      std::string error;

      if (m_config.probes().git_fetch(dependency->fetch_git, dependency->fetch_tag, dest, error))
      {
        dependency->found      = true;
        dependency->source_dir = dest.generic_string();
      }
      else
      {
        emit_error(DiagnosticCode::FetchFailed, node.fetch->span,
                   "failed to fetch '" + dependency->package + "'", error);
      }
    }
    else
    {
      emit_error(DiagnosticCode::FetchFailed, node.fetch->span,
                 "url fetch is not supported yet; use git",
                 "fetch { git \"...\" tag \"...\" }");
    }
  }
  else
  {
    //
    // system dependency: probe via pkg-config. Meta backends re-discover at
    // configure time (find_package); the probe feeds `.found` conditions and
    // lower backends.
    //

    auto& probes = m_config.probes();

    dependency->found = probes.pkg_config_exists(dependency->package);

    if (dependency->found)
    {
      dependency->version   = probes.pkg_config_modversion(dependency->package);
      dependency->cflags    = probes.pkg_config_cflags(dependency->package);
      dependency->libraries = probes.pkg_config_libs(dependency->package);

      //
      // version constraint check: <op><version> with op one of
      // >= <= == > <. Checked against the pkg-config-discovered version.
      //

      if (dependency->version_constraint && !dependency->version.empty())
      {
        const auto& constraint = *dependency->version_constraint;

        size_t op_len = 0;

        BinaryOperator op = BinaryOperator::Equal;

        if (constraint.starts_with(">="))
        {
          op     = BinaryOperator::GreaterEqual;
          op_len = 2;
        }
        else if (constraint.starts_with("<="))
        {
          op     = BinaryOperator::LessEqual;
          op_len = 2;
        }
        else if (constraint.starts_with("=="))
        {
          op     = BinaryOperator::Equal;
          op_len = 2;
        }
        else if (constraint.starts_with(">"))
        {
          op     = BinaryOperator::Greater;
          op_len = 1;
        }
        else if (constraint.starts_with("<"))
        {
          op     = BinaryOperator::Less;
          op_len = 1;
        }

        if (op_len != 0)
        {
          const auto wanted = constraint.substr(op_len);

          const auto ordering = value_compare(Value{dependency->version}, Value{wanted});

          bool satisfied = true;

          if (ordering)
          {
            switch (op)
            {
              case BinaryOperator::GreaterEqual:
                satisfied = *ordering >= 0;
                break;
              case BinaryOperator::LessEqual:
                satisfied = *ordering <= 0;
                break;
              case BinaryOperator::Equal:
                satisfied = *ordering == 0;
                break;
              case BinaryOperator::Greater:
                satisfied = *ordering > 0;
                break;
              case BinaryOperator::Less:
                satisfied = *ordering < 0;
                break;
              default:
                break;
            }
          }

          if (!satisfied)
          {
            if (dependency->required)
            {
              emit_error(DiagnosticCode::DependencyVersionMismatch, node.span,
                         "dependency '" + dependency->package + "' version " +
                           dependency->version + " does not satisfy '" + constraint + "'",
                         "upgrade the system package or relax the constraint");
            }
            else
            {
              dependency->found = false;
            }
          }
        }
      }
    }
  }

  m_graph.dependencies.push_back(dependency);

  m_dependency_by_name[dependency->name] = dependency;

  m_config.set_dependency_found(dependency->name, dependency->found);
}

void GraphLoweringPass::visit_dependency(DependencyNode& node)
{
  resolve_dependency_node(node);
}

void GraphLoweringPass::visit_generate(GenerateNode& node)
{
  auto inputs  = m_evaluator.eval_string_array(node.inputs);
  auto outputs = m_evaluator.eval_string_array(node.outputs);

  if (!inputs || !outputs)
  {
    return;
  }

  auto* rule = m_context.make<GenerateRule>();

  rule->name     = std::string(node.name.view());
  rule->inputs   = *std::move(inputs);
  rule->outputs  = *outputs;
  rule->root_dir = m_current_dir;
  rule->span     = node.span;

  //
  // command interpolation with ${inputs}/${outputs[N]} in scope
  //

  std::unordered_map<std::string, Value> local_values;

  local_values.emplace("inputs", Value{rule->inputs});
  local_values.emplace("outputs", Value{rule->outputs});

  m_evaluator.set_local_values(&local_values);

  auto command = m_evaluator.eval_string(node.command);

  m_evaluator.set_local_values(nullptr);

  if (!command)
  {
    return;
  }

  rule->command = *std::move(command);

  m_graph.generates.push_back(rule);

  m_config.set_generate_outputs(rule->name, rule->outputs);

  for (const auto& output : rule->outputs)
  {
    m_generate_outputs[output] = rule;
  }
}

void GraphLoweringPass::visit_test(TestNode& node)
{
  if (!node.run_target)
  {
    return;
  }

  TestCase test;

  test.name = std::string(node.name.view());
  test.span = node.span;

  if (node.timeout)
  {
    test.timeout = *node.timeout;
  }

  if (node.args)
  {
    if (auto args = m_evaluator.eval_string_array(node.args))
    {
      test.args = *std::move(args);
    }
  }

  m_graph.tests.push_back(std::move(test));

  m_pending_tests.push_back(PendingTest{.test        = &m_graph.tests.back(),
                                        .target_name = node.run_target->name,
                                        .span        = node.run_target->span});
}

void GraphLoweringPass::visit_subdir(SubdirNode& node)
{
  const auto& unit = (*m_units)[m_current_unit];

  if (!unit.children)
  {
    return;
  }

  const auto found = unit.children->find(&node);

  if (found == unit.children->end())
  {
    //
    // the child failed to load; the pipeline already reported it
    //

    return;
  }

  const auto  previous_unit = m_current_unit;
  const auto  previous_dir  = m_current_dir;

  m_current_unit = found->second;
  m_current_dir  = (*m_units)[m_current_unit].dir;

  walk((*m_units)[m_current_unit].unit->statements);

  m_current_unit = previous_unit;
  m_current_dir  = previous_dir;
}

void GraphLoweringPass::visit_install_headers(InstallHeadersNode& node)
{
  auto files = m_evaluator.eval_string_array(node.files);

  if (!files)
  {
    return;
  }

  InstallRule rule;

  rule.kind     = InstallKind::Headers;
  rule.files    = *std::move(files);
  rule.root_dir = m_current_dir;
  rule.span     = node.span;

  m_graph.installs.push_back(std::move(rule));
}

void GraphLoweringPass::visit_install_data(InstallDataNode& node)
{
  auto files = m_evaluator.eval_string_array(node.files);

  if (!files)
  {
    return;
  }

  InstallRule rule;

  rule.kind     = InstallKind::Data;
  rule.files    = *std::move(files);
  rule.dir      = node.dir;
  rule.root_dir = m_current_dir;
  rule.span     = node.span;

  m_graph.installs.push_back(std::move(rule));
}

void GraphLoweringPass::wire_pending()
{
  for (const auto& pending : m_pending_deps)
  {
    if (const auto target = m_target_by_name.find(std::string(pending.name.view()));
        target != m_target_by_name.end())
    {
      pending.consumer->dependencies.push_back(Dependency{
        .target = target->second, .visibility = pending.visibility, .span = pending.span});

      continue;
    }

    if (const auto dependency = m_dependency_by_name.find(std::string(pending.name.view()));
        dependency != m_dependency_by_name.end())
    {
      pending.consumer->external_dependencies.push_back(ExternalDependencyRef{
        .dependency = dependency->second, .visibility = pending.visibility, .span = pending.span});

      continue;
    }

    emit_error(DiagnosticCode::InvalidIdentifierReference, pending.span,
               "'" + std::string(pending.name.view()) + "' is not part of this configuration",
               "the target or dependency it names was excluded by a configure-time condition");
  }

  for (const auto& pending : m_pending_tests)
  {
    if (const auto target = m_target_by_name.find(std::string(pending.target_name.view()));
        target != m_target_by_name.end())
    {
      pending.test->run = target->second;

      continue;
    }

    emit_error(DiagnosticCode::InvalidIdentifierReference, pending.span,
               "test target '" + std::string(pending.target_name.view()) +
                 "' is not part of this configuration",
               "run names an executable target");
  }
}

void GraphLoweringPass::apply_project_defaults()
{
  for (auto* target : m_graph.targets)
  {
    if (target->type == TargetType::Interface)
    {
      continue;
    }

    if (!target->cxx_standard && m_graph.default_cpp_std)
    {
      target->cxx_standard = m_graph.default_cpp_std;
    }

    if (!target->c_standard && m_graph.default_c_std)
    {
      target->c_standard = m_graph.default_c_std;
    }

    if (!target->fortran_standard && m_graph.default_fortran_std)
    {
      target->fortran_standard = m_graph.default_fortran_std;
    }

    if (!target->pic && target->type != TargetType::Interface)
    {
      target->pic = m_graph.default_pic;
    }
  }
}

} // namespace Melon
