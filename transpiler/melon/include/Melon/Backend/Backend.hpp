#pragma once

#include <ostream>
#include <vector>

#include <Melon/Backend/BackendGraph.hpp>

#include <Melon/Diagnostics/Diagnostic.hpp>

namespace Melon
{

class Backend
{
public:
  Backend() = default;

  virtual ~Backend() = default;

  virtual auto emit(std::ostream& stream, const BackendGraph& graph) -> void = 0;

  //
  // diagnostics produced during emit(). The default is empty; in v2 neither
  // backend emits from emit() (validation passes own every check), but the
  // channel stays available for genuinely emit-time-only failures.
  //

  [[nodiscard]]
  auto diagnostics() const -> const std::vector<Diagnostic>& { return m_diagnostics; }

protected:
  std::vector<Diagnostic> m_diagnostics;
};

} // namespace Melon
