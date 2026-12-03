#include <iostream>

#include <Melon/CLI/Commands/Graph.hpp>
#include <Melon/CLI/DiagnosticReporter.hpp>
#include <Melon/CLI/FrontendPipeline.hpp>
#include <Melon/Graph/GraphPrinter.hpp>

namespace Melon
{

auto run_graph_command(const CLIContext& context) -> int
{
  auto result = FrontendPipeline::graph(FrontendPipeline::parse(context.filepath),
                                        context.configure);

  const auto summary =
    DiagnosticReporter::render_all(std::cerr, result, context.render_options,
                                   context.diagnostic_filter);

  for (const auto& message : result.build_graph.messages)
  {
    std::cerr << "message: " << message << '\n';
  }

  if (!result.success || summary.had_errors)
  {
    return 1;
  }

  GraphPrinter::print(std::cout, result.build_graph, context.render_options.unicode);

  return 0;
}

} // namespace Melon
