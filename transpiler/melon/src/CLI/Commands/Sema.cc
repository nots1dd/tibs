#include <iostream>

#include <Melon/CLI/Commands/Sema.hpp>
#include <Melon/CLI/DiagnosticReporter.hpp>
#include <Melon/CLI/FileUtils.hpp>
#include <Melon/CLI/FrontendPipeline.hpp>

namespace Melon
{

auto run_sema_command(const CLIContext& context) -> int
{
  auto result = FrontendPipeline::analyze_source(context.filepath, read_file(context.filepath));

  const auto summary =
    DiagnosticReporter::render_all(std::cerr, result, context.render_options,
                                   context.diagnostic_filter);

  //
  // `result.success` reflects pre-filter severity; --Werror can promote a
  // surviving warning into an error and we honour that here.
  //

  if (!result.success || summary.had_errors)
  {
    return 1;
  }

  std::cout << "semantic analysis successful\n";

  return 0;
}

} // namespace Melon
