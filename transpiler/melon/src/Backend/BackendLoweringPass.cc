#include <Melon/Backend/BackendLoweringPass.hpp>

namespace Melon
{

BackendLoweringPass::BackendLoweringPass(BackendContext& context)

    : m_context(context)
{
}

auto BackendLoweringPass::run(const BuildGraph& graph)

  -> BackendGraph
{
  m_graph.project_name    = graph.project_name;
  m_graph.project_version = graph.project_version;
  m_graph.languages       = graph.languages;
  m_graph.root_dir        = graph.root_dir;

  //
  // external dependencies: value copies, referenced by index.
  //

  m_dependency_index.clear();

  for (const auto* dependency : graph.dependencies)
  {
    m_dependency_index[dependency] = m_graph.dependencies.size();

    m_graph.dependencies.push_back(*dependency);
  }

  //
  // generate rules: value copies, referenced by index.
  //

  m_generate_index.clear();

  for (const auto* rule : graph.generates)
  {
    m_generate_index[rule] = m_graph.generates.size();

    m_graph.generates.push_back(*rule);
  }

  //
  // phase 1:
  // lower all backend targets
  //

  for (auto* target : graph.targets)
  {
    lower_target(target);
  }

  //
  // phase 2:
  // lower dependency edges (targets, external dependencies, generate edges)
  //

  for (auto* graph_target : graph.targets)
  {
    auto* backend_target = m_targets.at(graph_target);

    for (const auto& dependency : graph_target->dependencies)
    {
      if (!dependency.target)
      {
        continue;
      }

      auto found = m_targets.find(dependency.target);

      if (found == m_targets.end())
      {
        continue;
      }

      backend_target->dependencies.push_back(BackendDependency{
        .target = found->second, .visibility = dependency.visibility, .span = dependency.span});
    }

    for (const auto& external : graph_target->external_dependencies)
    {
      if (!external.dependency)
      {
        continue;
      }

      backend_target->external_dependencies.push_back(
        BackendExternalDependency{.index      = m_dependency_index.at(external.dependency),
                                  .visibility = external.visibility,
                                  .span       = external.span});
    }

    for (const auto* rule : graph_target->generate_edges)
    {
      backend_target->generate_edges.push_back(m_generate_index.at(rule));
    }
  }

  //
  // tests: remap the run pointer to the lowered target.
  //

  for (const auto& test : graph.tests)
  {
    BackendTestCase lowered;

    lowered.name    = test.name;
    lowered.args    = test.args;
    lowered.timeout = test.timeout;
    lowered.span    = test.span;

    if (test.run)
    {
      if (const auto found = m_targets.find(test.run); found != m_targets.end())
      {
        lowered.run = found->second;
      }
    }

    m_graph.tests.push_back(std::move(lowered));
  }

  m_graph.installs   = graph.installs;
  m_graph.raw_blocks = graph.raw_blocks;

  return m_graph;
}

auto BackendLoweringPass::lower_target(BuildTarget* target)

  -> BackendTarget*
{
  auto found = m_targets.find(target);

  if (found != m_targets.end())
  {
    return found->second;
  }

  auto* backend_target = m_context.make<BackendTarget>();

  //
  // identity
  //

  backend_target->id = target->id;

  backend_target->type = target->type;

  backend_target->name =
    target->backend_name.empty() ? std::string(target->name.view()) : target->backend_name;

  backend_target->span = target->span;

  backend_target->root_dir = target->root_dir;

  //
  // output
  //

  backend_target->output = target->output_name.value_or(backend_target->name);

  //
  // sources
  //

  for (const auto& source : target->sources)
  {
    backend_target->sources.push_back(
      {.path = source.path, .generated = source.generated, .span = source.span});
  }

  //
  // include dirs
  //

  for (const auto& include : target->include_dirs)
  {
    backend_target->include_dirs.push_back(
      {.path = include.path, .span = include.span, .visibility = include.visibility});
  }

  //
  // defines
  //

  for (const auto& define : target->defines)
  {
    backend_target->defines.push_back(
      {.value = define.value, .span = define.span, .visibility = define.visibility});
  }

  //
  // compile options
  //

  for (const auto& option : target->compile_options)
  {
    backend_target->compile_options.push_back(
      {.value = option.value, .span = option.span, .visibility = option.visibility});
  }

  //
  // link options
  //

  for (const auto& option : target->link_options)
  {
    backend_target->link_options.push_back(
      {.value = option.value, .span = option.span, .visibility = option.visibility});
  }

  //
  // link libraries (raw names from deps string entries)
  //

  for (const auto& link : target->link_libraries)
  {
    backend_target->link_libraries.push_back(
      {.value = link.value, .span = link.span, .visibility = link.visibility});
  }

  //
  // aliases, standards, pic, install
  //

  backend_target->aliases          = target->aliases;
  backend_target->cxx_standard     = target->cxx_standard;
  backend_target->c_standard       = target->c_standard;
  backend_target->fortran_standard = target->fortran_standard;
  backend_target->pic              = target->pic;
  backend_target->output_name      = target->output_name;
  backend_target->install          = target->install;

  //
  // tagged native blocks
  //

  backend_target->native_blocks = target->native_blocks;

  //
  // registration
  //

  m_targets[target] = backend_target;

  m_graph.targets.push_back(backend_target);

  return backend_target;
}

} // namespace Melon
