#include <Melon/CLI/DiagnosticReporter.hpp>

#include <Melon/Diagnostics/DiagnosticRenderer.hpp>

namespace Melon
{

namespace
{

auto render_each(std::ostream& stream, const std::vector<Diagnostic>& diagnostics,
                 const SourceManager& source_manager, const DiagnosticRenderOptions& options,
                 const DiagnosticFilter& filter) -> DiagnosticReportSummary
{
  DiagnosticReportSummary summary;

  for (const auto& diagnostic : diagnostics)
  {
    const auto effective = filter.effective(diagnostic);

    if (!effective)
    {
      continue;
    }

    //
    // honour the filter's severity upgrade (-Werror) by mutating only the
    // value the renderer sees; the underlying Diagnostic stays untouched so
    // multiple readers of the same diagnostic list keep their independent
    // policies.
    //

    Diagnostic effective_diagnostic = diagnostic;

    effective_diagnostic.severity = *effective;

    DiagnosticRenderer::render(stream, effective_diagnostic, source_manager, options);

    if (*effective == DiagnosticSeverity::Error || *effective == DiagnosticSeverity::Fatal)
    {
      summary.had_errors = true;
    }
  }

  return summary;
}

} // namespace

auto DiagnosticReporter::render_syntax(std::ostream& stream, const FrontendResult& result,
                                       const DiagnosticRenderOptions& options,
                                       const DiagnosticFilter&        filter)
  -> DiagnosticReportSummary
{
  auto summary = render_each(stream, result.diagnostics, result.source_manager, options, filter);

  //
  // subdir children render against their own source managers
  //

  for (const auto& child : result.children)
  {
    const auto child_summary = render_syntax(stream, *child, options, filter);

    summary.had_errors = summary.had_errors || child_summary.had_errors;
  }

  return summary;
}

auto DiagnosticReporter::render_semantic(std::ostream& stream, const FrontendResult& result,
                                         const DiagnosticRenderOptions& options,
                                         const DiagnosticFilter&        filter)
  -> DiagnosticReportSummary
{
  auto summary =
    render_each(stream, result.semantic_diagnostics, result.source_manager, options, filter);

  for (const auto& child : result.children)
  {
    const auto child_summary = render_semantic(stream, *child, options, filter);

    summary.had_errors = summary.had_errors || child_summary.had_errors;
  }

  return summary;
}

auto DiagnosticReporter::render_all(std::ostream& stream, const FrontendResult& result,
                                    const DiagnosticRenderOptions& options,
                                    const DiagnosticFilter&        filter)
  -> DiagnosticReportSummary
{
  auto syntax = render_syntax(stream, result, options, filter);

  auto semantic = render_semantic(stream, result, options, filter);

  return DiagnosticReportSummary{.had_errors = syntax.had_errors || semantic.had_errors};
}

auto DiagnosticReporter::render_list(std::ostream& stream, const std::vector<Diagnostic>& diagnostics,
                                     const SourceManager&           source_manager,
                                     const DiagnosticRenderOptions& options,
                                     const DiagnosticFilter&        filter)
  -> DiagnosticReportSummary
{
  return render_each(stream, diagnostics, source_manager, options, filter);
}

} // namespace Melon
