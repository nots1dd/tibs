#pragma once

#include <ostream>
#include <vector>

#include <Melon/Backend/BackendGraph.hpp>

#include <Melon/Backend/Toolchain.hpp>
#include <Melon/Diagnostics/Diagnostic.hpp>

namespace Melon
{

class Backend
{
public:
  explicit Backend(Toolchain toolchain = {})

      : m_toolchain(std::move(toolchain))
  {
  }

  virtual ~Backend() = default;

  virtual auto emit(std::ostream& stream, const BackendGraph& graph) -> void = 0;

  //
  // diagnostics produced during emit(). The default is empty; backends that
  // skip or downgrade Melon constructs they cannot express (e.g. NinjaBackend
  // dropping a `raw {}` block) should populate this and the CLI Backend
  // command will render the entries via DiagnosticReporter.
  //

  [[nodiscard]]
  auto diagnostics() const -> const std::vector<Diagnostic>& { return m_diagnostics; }

protected:
  Toolchain m_toolchain;

  std::vector<Diagnostic> m_diagnostics;
};

} // namespace Melon
