#include <iostream>

#include <Melon/CLI/Commands/Lex.hpp>
#include <Melon/CLI/FrontendPipeline.hpp>

#include <Melon/Diagnostics/DiagnosticRenderer.hpp>
#include <Melon/Diagnostics/ErrorCodes.hpp>
#include <Melon/Diagnostics/TokenPrinter.hpp>

namespace Melon
{

//
// lex prints an extra one-line code/title summary after each diagnostic
// because the lexer is the first stage users hit; the summary helps explain
// the code's meaning without forcing them to grep ErrorCodes.hpp. The other
// commands skip this and use DiagnosticReporter directly.
//

static void print_summary(const Diagnostic& diagnostic)
{
  auto info = diagnostic_code_info(diagnostic.code);

  std::cerr << '\n';

  std::cerr << "  [" << info.code << "] " << info.title << '\n';

  std::cerr << "  " << info.description << '\n';
}

auto run_lex_command(const CLIContext& context) -> int
{
  auto result = FrontendPipeline::lex(context.filepath);

  if (!result.success)
  {
    bool any_error = false;

    for (const auto& diagnostic : result.diagnostics)
    {
      const auto effective = context.diagnostic_filter.effective(diagnostic);

      if (!effective)
      {
        continue;
      }

      Diagnostic display = diagnostic;

      display.severity = *effective;

      DiagnosticRenderer::render(std::cerr, display, result.source_manager,
                                 context.render_options);

      print_summary(display);

      if (*effective == DiagnosticSeverity::Error || *effective == DiagnosticSeverity::Fatal)
      {
        any_error = true;
      }
    }

    return any_error ? 1 : 0;
  }

  for (const auto& token : result.tokens)
  {
    print_token(std::cout, token);
  }

  return 0;
}

} // namespace Melon
