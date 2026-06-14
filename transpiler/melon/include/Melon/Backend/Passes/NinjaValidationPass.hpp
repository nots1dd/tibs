#pragma once

#include <string>

#include <Melon/Backend/BackendValidationPass.hpp>

namespace Melon
{

//
// Validation pass run before NinjaBackend::emit. Walks the BackendGraph and
// emits a B003 UnsupportedBackendFeature warning for every Melon construct
// the Ninja backend cannot express. Severity is Warning so the build still
// proceeds (with `# skipped` comments in the output); --Werror upgrades any
// surviving warning to an error.
//
// What this pass flags (and what NinjaBackend will skip during emit):
//
//   * project-scope BuildDirectives (option, let, message, if/else,
//     fetch_content, package, include, raw NativeBlock)
//   * conditional `TargetProperty` directives nested inside target bodies
//   * per-target native_blocks (raw CMake on a target)
//
// What this pass does NOT flag (because NinjaBackend supports it):
//
//   * sources, include_dirs, defines, compile_options, link, depends,
//     aliases, cpp_standard / c_standard / fortran_standard
//   * executable / static_library / shared_library / interface target kinds
//

class NinjaValidationPass final : public BackendValidationPass
{
public:
  auto run(BackendGraph& graph) -> void override;

private:
  //
  // shared formatting helper: push a Warning-severity B003 against `span`
  // with the given short description (used as both the primary label tail
  // and to form the help line).
  //

  auto report_skip(SourceSpan span, const std::string& what) -> void;
};

} // namespace Melon
