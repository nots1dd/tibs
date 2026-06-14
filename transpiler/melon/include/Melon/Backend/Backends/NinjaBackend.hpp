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
// Important scope note: Ninja is a build *executor*, not a generator. It
// consumes a pre-baked file with exact commands, inputs, and outputs. Melon's
// language surface (option, let, message, if/else, raw, fetch_content,
// package, include, string interpolation) is largely CMake-shaped and has no
// direct Ninja equivalent. The NinjaBackend therefore accepts a strict
// subset of Melon and emits `# skipped:` comments for everything outside it.
//
// What is supported:
//   * executable / static_library / shared_library targets
//   * sources, include_dirs, defines, compile_options, link, depends
//   * visibility propagation (PUBLIC and INTERFACE contributions from deps
//     flow into consumers; PRIVATE stays with the declaring target)
//   * cpp_standard / c_standard / fortran_standard → -std=... flags
//   * aliases (emitted as Ninja phony rules)
//
// What is skipped (with a comment so the user can see what was dropped):
//   * project-scope option / let / message / if / raw / include /
//     fetch_content / package directives
//   * per-target native_blocks (raw CMake)
//   * per-target directives (TargetProperty inside conditionals)
//   * interface library targets become a `build <name>: phony` with no inputs
//
// The output uses `$builddir` (defaulting to `build/`) so the user can
// override on the ninja command line.
//

class NinjaBackend final : public Backend
{
public:
  using Backend::Backend;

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
  // dependency graph. The transitive walk inspects each dep's PUBLIC and
  // INTERFACE entries (the entries a CMake consumer would inherit through
  // target_link_libraries).
  //
  [[nodiscard]]
  auto compute_effective(const BackendTarget& target) const -> EffectiveFlags;

  auto emit_rules(std::ostream& stream) const -> void;

  auto emit_target(std::ostream& stream, const BackendTarget& target) const -> void;

  auto emit_skipped_directives(std::ostream& stream, const BackendGraph& graph) -> void;

  [[nodiscard]]
  auto target_output(const BackendTarget& target) const -> std::string;
};

} // namespace Melon
