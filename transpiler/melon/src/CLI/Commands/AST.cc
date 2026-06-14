#include <iostream>

#include <Melon/AST/ASTPrinter.hpp>
#include <Melon/CLI/Commands/AST.hpp>
#include <Melon/CLI/DiagnosticReporter.hpp>
#include <Melon/CLI/FrontendPipeline.hpp>

namespace Melon
{

auto run_ast_command(const CLIContext& context) -> int
{
  auto result = FrontendPipeline::parse(context.filepath);

  if (!result.success)
  {
    DiagnosticReporter::render_syntax(std::cerr, result, context.render_options,
                                      context.diagnostic_filter);

    return 1;
  }

  ASTPrinter printer(std::cout);

  printer.print(result.unit);

  return 0;
}

} // namespace Melon
