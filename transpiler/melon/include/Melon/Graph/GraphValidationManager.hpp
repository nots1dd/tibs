#pragma once

#include <memory>
#include <vector>

#include <Melon/Graph/GraphPass.hpp>

namespace Melon
{

class GraphValidationManager
{
public:
  template <typename T, typename... Args>
  auto add_pass(Args&&... args) -> void
  {
    m_passes.push_back(std::make_unique<T>(std::forward<Args>(args)...));
  }

  auto run(BuildGraph& graph) -> void;

  [[nodiscard]]
  auto diagnostics() const -> const std::vector<Diagnostic>&;

private:
  std::vector<std::unique_ptr<GraphPass>> m_passes;

  std::vector<Diagnostic> m_diagnostics;
};

} // namespace Melon
