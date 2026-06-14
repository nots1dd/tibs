#include <Melon/Diagnostics/DiagnosticBuilder.hpp>

#include <Melon/Graph/Passes/SelfDependencyPass.hpp>

namespace Melon
{

auto SelfDependencyPass::run(BuildGraph& graph) -> void
{
  for (auto* target : graph.targets)
  {
    if (!target)
    {
      continue;
    }

    for (const auto& dependency : target->dependencies)
    {
      if (!dependency.target)
      {
        continue;
      }

      if (dependency.target != target)
      {
        continue;
      }

      m_diagnostics.push_back(
        DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::SelfDependency)
          .primary(dependency.span, "target depends on itself")
          .note("target '" + std::string(target->name.view()) + "' depends on itself")
          .help("remove the self dependency")
          .build());
    }
  }
}

} // namespace Melon
