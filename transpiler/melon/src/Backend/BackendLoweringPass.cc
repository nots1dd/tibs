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
  m_graph.project_name = graph.project_name;
  m_graph.directives   = graph.directives;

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
  // lower dependency edges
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
  }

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

  //
  // output
  //

  backend_target->output = backend_target->name;

  //
  // sources
  //

  for (const auto& source : target->sources)
  {
    backend_target->sources.push_back({.path = source.path, .span = source.span});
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
  // link libraries (raw names, separate from depends)
  //

  for (const auto& link : target->link_libraries)
  {
    backend_target->link_libraries.push_back(
      {.value = link.value, .span = link.span, .visibility = link.visibility});
  }

  //
  // aliases, standards
  //

  backend_target->aliases          = target->aliases;
  backend_target->cxx_standard     = target->cxx_standard;
  backend_target->c_standard       = target->c_standard;
  backend_target->fortran_standard = target->fortran_standard;

  //
  // native blocks
  //

  backend_target->native_blocks = target->native_blocks;
  backend_target->directives    = target->directives;

  //
  // registration
  //

  m_targets[target] = backend_target;

  m_graph.targets.push_back(backend_target);

  return backend_target;
}

} // namespace Melon
