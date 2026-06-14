#pragma once

#include <ostream>
#include <vector>

#include <Melon/CLI/FrontendResult.hpp>
#include <Melon/Diagnostics/DiagnosticFilter.hpp>
#include <Melon/Diagnostics/DiagnosticRenderOptions.hpp>
#include <Melon/Diagnostics/SourceManager.hpp>

namespace Melon
{

//
// shared diagnostic-rendering glue for the per-stage CLI commands. Every
// command used to copy the same loop body; centralising it keeps the
// renderer call shape consistent (same SourceManager, same options) and
// makes adding a new diagnostic bucket a one-line change.
//
// All render entry points accept a DiagnosticFilter — the CLI assembles one
// from --suppress / --Werror / --no-warnings / --no-notes and threads it
// through. The filter can drop a diagnostic entirely or upgrade its
// severity; render functions also report whether any error-class diagnostic
// passed the filter (so callers can flip the exit code on --Werror without
// reaching into the loop).
//

struct DiagnosticReportSummary
{
  //
  // true when at least one rendered diagnostic ended up at Error/Fatal
  // severity. Caller uses this to decide success vs. failure under
  // --Werror, where a Warning becomes an Error post-filter.
  //
  bool had_errors = false;
};

class DiagnosticReporter
{
public:
  //
  // render lexer/parser diagnostics from a FrontendResult.
  //
  static auto render_syntax(std::ostream& stream, const FrontendResult& result,
                            const DiagnosticRenderOptions& options,
                            const DiagnosticFilter&        filter = {})
    -> DiagnosticReportSummary;

  //
  // render semantic (and graph/backend) diagnostics from a FrontendResult.
  //
  static auto render_semantic(std::ostream& stream, const FrontendResult& result,
                              const DiagnosticRenderOptions& options,
                              const DiagnosticFilter&        filter = {})
    -> DiagnosticReportSummary;

  //
  // render every diagnostic bucket on `result` in pipeline order.
  //
  static auto render_all(std::ostream& stream, const FrontendResult& result,
                         const DiagnosticRenderOptions& options,
                         const DiagnosticFilter&        filter = {})
    -> DiagnosticReportSummary;

  //
  // render an explicit list of diagnostics against a source_manager. Used by
  // the Backend command to surface backend-emitted diagnostics (e.g.
  // NinjaBackend's B003 for skipped constructs) through the same pipeline.
  //
  static auto render_list(std::ostream& stream, const std::vector<Diagnostic>& diagnostics,
                          const SourceManager&           source_manager,
                          const DiagnosticRenderOptions& options,
                          const DiagnosticFilter&        filter = {})
    -> DiagnosticReportSummary;
};

} // namespace Melon
