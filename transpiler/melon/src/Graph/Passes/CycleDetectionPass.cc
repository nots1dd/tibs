#include <Melon/Graph/Passes/CycleDetectionPass.hpp>
#include <Melon/Diagnostics/DiagnosticBuilder.hpp>

namespace Melon
{

auto CycleDetectionPass::dfs(BuildTarget* target) -> bool
{
  if (m_active.contains(target))
  {
    m_diagnostics.push_back(

      DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::CyclicDependency)
        .note("cyclic dependency detected involving '" + std::string(target->name.view()) + "'")
        .help("remove circular target dependencies")
        .build());

    return true;
  }

  if (m_visited.contains(target))
  {
    return false;
  }

  m_visited.insert(target);

  m_active.insert(target);

  for (const auto& dependency : target->dependencies)
  {
    dfs(dependency.target);
  }

  m_active.erase(target);

  return false;
}

auto CycleDetectionPass::run(BuildGraph& graph) -> void
{
  m_visited.clear();

  m_active.clear();

  for (auto* target : graph.targets)
  {
    dfs(target);
  }
}

} // namespace Melon
