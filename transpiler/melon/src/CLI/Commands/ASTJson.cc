#include <iostream>

#include <Melon/AST/ASTJsonDumper.hpp>
#include <Melon/CLI/Commands/ASTJson.hpp>
#include <Melon/CLI/DiagnosticReporter.hpp>
#include <Melon/CLI/FrontendPipeline.hpp>

namespace Melon
{

auto run_ast_json_command(const CLIContext& context) -> int
{
  auto result = FrontendPipeline::parse(context.filepath);

  if (!result.success)
  {
    DiagnosticReporter::render_syntax(std::cerr, result, context.render_options,
                                      context.diagnostic_filter);

    return 1;
  }

  ASTJsonDumper dumper;

  auto json = dumper.dump(result.unit);

  std::cout << json.dump(2) << '\n';

  return 0;
}

} // namespace Melon
