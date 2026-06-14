#pragma once

#include <vector>

#include <Melon/Diagnostics/Diagnostic.hpp>
#include <Melon/Graph/BuildGraph.hpp>

namespace Melon
{

class GraphPass
{
public:
  virtual ~GraphPass() = default;

  virtual auto run(BuildGraph& graph) -> void = 0;

  [[nodiscard]]
  auto diagnostics() const -> const std::vector<Diagnostic>&
  {
    return m_diagnostics;
  }

protected:
  std::vector<Diagnostic> m_diagnostics;
};

} // namespace Melon
