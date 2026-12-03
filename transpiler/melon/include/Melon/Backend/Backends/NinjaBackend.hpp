#pragma once

#include <ostream>
#include <string>
#include <vector>

#include <Melon/Backend/Backend.hpp>
#include <Melon/Backend/BackendTarget.hpp>

namespace Melon
{

//
// Ninja build-file emitter.
//
// Ninja is a build *executor*: it consumes a pre-baked file with exact
// commands, inputs, and outputs. In v2 that matches Melon's model exactly —
// the configure step already resolved every option, condition, probe, and
// fetch, so the graph this backend sees is concrete. There is no "skipped"
// surface beyond raw blocks tagged for other backends (silently ignored) and
// fetched dependencies that ship no melon.build (flagged by
// NinjaValidationPass).
//
// Supported: all target kinds (interface → phony), sources, include_dirs,
// defines, compile_options, link_options, deps (targets, external
// dependencies via pkg-config flags, raw system libraries), pic, standards,
// output_name, aliases, generate rules, tests, install rules, raw ninja
// blocks.
//

class NinjaBackend final : public Backend
{
public:


  auto emit(std::ostream& stream, const BackendGraph& graph) -> void override;

private:
  struct EffectiveFlags
  {
    std::vector<std::string> includes;
    std::vector<std::string> defines;
    std::vector<std::string> compile_options;
    std::vector<std::string> link_libs;
    std::vector<std::string> link_inputs;
  };

  //
  // resolve the effective compile/link entries for `target` after walking the
  // dependency graph. The walk inspects each dep's PUBLIC and INTERFACE
  // entries (the entries a CMake consumer would inherit through
  // target_link_libraries). Multi-hop transitive chasing is a known
  // limitation.
  //
  [[nodiscard]]
  auto compute_effective(const BackendTarget& target, const BackendGraph& graph) const
    -> EffectiveFlags;

  auto emit_rules(std::ostream& stream) const -> void;

  auto emit_generates(std::ostream& stream, const BackendGraph& graph) const -> void;

  auto emit_target(std::ostream& stream, const BackendTarget& target, const BackendGraph& graph)
    const -> void;

  auto emit_tests(std::ostream& stream, const BackendGraph& graph) const -> void;

  auto emit_install(std::ostream& stream, const BackendGraph& graph) const -> void;

  //
  // build-statement path for a source: generated sources live under
  // $builddir, real sources render absolute.
  //

  [[nodiscard]]
  auto source_path(const BackendSourceFile& source) const -> std::string;

  [[nodiscard]]
  auto target_output(const BackendTarget& target) const -> std::string;
};

} // namespace Melon
