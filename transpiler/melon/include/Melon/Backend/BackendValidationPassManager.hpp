#pragma once

#include <memory>
#include <vector>

#include <Melon/Backend/BackendValidationPass.hpp>

namespace Melon
{

class BackendValidationManager
{
public:
  template <typename T, typename... Args>
  auto add_pass(Args&&... args) -> void
  {
    m_passes.push_back(

      std::make_unique<T>(std::forward<Args>(args)...));
  }

  auto run(BackendGraph& graph) -> void;

  [[nodiscard]]
  auto diagnostics() const -> const std::vector<Diagnostic>&;

private:
  std::vector<std::unique_ptr<BackendValidationPass>> m_passes;

  std::vector<Diagnostic> m_diagnostics;
};

} // namespace Melon
