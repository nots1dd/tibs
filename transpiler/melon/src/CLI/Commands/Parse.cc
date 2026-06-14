#include <iostream>

#include <Melon/CLI/Commands/Parse.hpp>
#include <Melon/CLI/DiagnosticReporter.hpp>
#include <Melon/CLI/FrontendPipeline.hpp>

namespace Melon
{

auto run_parse_command(const CLIContext& context) -> int
{
  auto result = FrontendPipeline::parse(context.filepath);

  if (!result.success)
  {
    DiagnosticReporter::render_syntax(std::cerr, result, context.render_options,
                                      context.diagnostic_filter);

    return 1;
  }

  std::cout << "parse successful\n";

  std::cout << "top-level statements: " << result.unit.statements.size() << '\n';

  return 0;
}

} // namespace Melon
