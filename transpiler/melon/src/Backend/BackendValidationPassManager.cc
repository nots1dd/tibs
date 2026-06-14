#include <Melon/Backend/BackendValidationPassManager.hpp>

namespace Melon
{

auto BackendValidationManager::run(BackendGraph& graph)

  -> void
{
  m_diagnostics.clear();

  for (auto& pass : m_passes)
  {
    pass->run(graph);

    const auto& diagnostics = pass->diagnostics();

    m_diagnostics.insert(m_diagnostics.end(), diagnostics.begin(), diagnostics.end());
  }
}

auto BackendValidationManager::diagnostics() const

  -> const std::vector<Diagnostic>&
{
  return m_diagnostics;
}

} // namespace Melon
