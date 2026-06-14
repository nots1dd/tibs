#pragma once

#include <string>
#include <vector>

#include <Melon/AST/PropertyNode.hpp>
#include <Melon/Lexer/SourceSpan.hpp>

namespace Melon
{

enum class BuildDirectiveKind
{
  Option,
  Variable,
  Message,
  NativeBlock,
  Conditional,
  Include,
  FetchContent,
  Package,

  //
  // a target-scoped property (compile_options, link, defines, include_dirs)
  // that appears inside a Conditional body. Outside conditionals these stay
  // on the BuildTarget itself and emit via the dedicated `emit_*` paths; only
  // the conditional case needs an inline directive so the call sits within
  // the if/endif braces.
  //
  TargetProperty,
};

//
// backend-agnostic key/value pair for directive arguments.
//
// used by directives like fetch_content that carry an open-ended
// set of parameters (url, tag, hash, branch, ...). each backend
// chooses how to translate the keys it knows about.
//
struct BuildDirectiveArgument
{
  std::string key;
  std::string value;
};

struct BuildDirective
{
  BuildDirectiveKind kind = BuildDirectiveKind::Message;

  //
  // span of the originating statement so backends can attach diagnostics
  // (e.g. NinjaBackend's "no equivalent for `raw {}`" warning) back to the
  // source line that produced the directive. Defaults to a zero span for
  // directives synthesised without a source position.
  //
  SourceSpan span;

  std::string name;

  std::string value;

  std::string description;

  std::vector<BuildDirective> then_directives;

  std::vector<BuildDirective> else_directives;

  std::vector<BuildDirectiveArgument> arguments;

  //
  // TargetProperty-only payload.
  //   target_name  — the CMake target the property attaches to.
  //   visibility   — PUBLIC / PRIVATE / INTERFACE (Default → PRIVATE).
  //   string_values — the values themselves (compile flags, library names, etc.).
  //

  std::string target_name;

  Visibility visibility = Visibility::Default;

  std::vector<std::string> string_values;
};

} // namespace Melon
