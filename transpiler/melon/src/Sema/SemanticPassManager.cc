#include <Melon/Sema/SemanticPassManager.hpp>

namespace Melon
{

auto SemanticPassManager::run(TranslationUnit& unit) -> void
{
  m_diagnostics.clear();

  for (auto& pass : m_passes)
  {
    pass->run(unit);

    const auto& diagnostics = pass->diagnostics();

    m_diagnostics.insert(m_diagnostics.end(), diagnostics.begin(), diagnostics.end());

    //
    // stop on failure
    //

    if (!diagnostics.empty())
    {
      return;
    }
  }
}

auto SemanticPassManager::diagnostics() const -> const std::vector<Diagnostic>&
{
  return m_diagnostics;
}

} // namespace Melon
