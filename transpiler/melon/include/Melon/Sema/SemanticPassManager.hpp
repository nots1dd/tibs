#pragma once

#include <memory>
#include <vector>

#include <Melon/Diagnostics/Diagnostic.hpp>
#include <Melon/Sema/SemanticPass.hpp>

namespace Melon
{

class SemanticPassManager
{
public:
  SemanticPassManager() = default;

  template <typename T, typename... Args>
  auto add_pass(Args&&... args) -> void
  {
    m_passes.push_back(std::make_unique<T>(std::forward<Args>(args)...));
  }

  auto run(TranslationUnit& unit) -> void;

  [[nodiscard]]
  auto diagnostics() const -> const std::vector<Diagnostic>&;

private:
  std::vector<std::unique_ptr<SemanticPass>> m_passes;

  std::vector<Diagnostic> m_diagnostics;
};

} // namespace Melon
