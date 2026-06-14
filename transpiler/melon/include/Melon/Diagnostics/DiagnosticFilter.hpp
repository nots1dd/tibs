#pragma once

#include <optional>
#include <set>
#include <string>
#include <string_view>

#include <Melon/Diagnostics/Diagnostic.hpp>
#include <Melon/Diagnostics/ErrorCodes.hpp>

namespace Melon
{

//
// User-controlled diagnostic policy assembled from CLI flags:
//
//   --suppress CODE     add CODE (e.g. "S002") to the silence set; can repeat
//   --no-warnings       silence every Warning
//   --no-notes          silence every Note
//   --Werror            upgrade Warnings to Errors (also flips success → false)
//
// `effective(diag)` returns the severity the renderer should use, or
// std::nullopt if the diagnostic should be dropped entirely. `should_render`
// is a thin wrapper for callers that do not care about the upgraded value.
//

struct DiagnosticFilter
{
  std::set<DiagnosticCode> suppressed;

  bool warnings_as_errors = false;

  bool hide_warnings = false;

  bool hide_notes = false;

  //
  // resolve a textual code (e.g. "S002") into the matching DiagnosticCode.
  // Returns nullopt for unknown strings. Used by the CLI to translate
  // `--suppress S002` into the enum value populated above.
  //

  [[nodiscard]]
  static auto parse_code(std::string_view text) -> std::optional<DiagnosticCode>;

  //
  // returns the severity the renderer should print this diagnostic at, or
  // nullopt to drop it. Suppression by code wins over severity rules.
  //

  [[nodiscard]]
  auto effective(const Diagnostic& diagnostic) const -> std::optional<DiagnosticSeverity>;

  //
  // convenience: did the filter drop this diagnostic?
  //

  [[nodiscard]]
  auto should_render(const Diagnostic& diagnostic) const -> bool
  {
    return effective(diagnostic).has_value();
  }
};

} // namespace Melon
