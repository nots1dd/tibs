#pragma once

#include <vector>

#include <Melon/Backend/BackendGraph.hpp>

#include <Melon/Diagnostics/Diagnostic.hpp>

namespace Melon
{

class BackendValidationPass
{
public:
  virtual ~BackendValidationPass() = default;

  virtual auto run(BackendGraph& graph) -> void = 0;

  [[nodiscard]]
  auto diagnostics() const

    -> const std::vector<Diagnostic>&
  {
    return m_diagnostics;
  }

protected:
  std::vector<Diagnostic> m_diagnostics;
};

} // namespace Melon
