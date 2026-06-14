#include <Tibs/Project/MelonDriver.hpp>

#include <iostream>
#include <sstream>

#include <Melon/Backend/Backends/CMakeBackend.hpp>
#include <Melon/CLI/DiagnosticReporter.hpp>
#include <Melon/CLI/FrontendPipeline.hpp>
#include <Melon/Diagnostics/DiagnosticRenderOptions.hpp>

#include <Tibs/Console.hpp>
#include <Tibs/Error.hpp>

namespace Tibs::Project
{

auto MelonDriver::transpile_cmake(const std::filesystem::path& melon_file) -> std::string
{
  Melon::DiagnosticRenderOptions options;
  options.color = Console::colors_enabled();

  //
  // Parse + lex. render_syntax surfaces lexer/parser diagnostics.
  //
  auto result = Melon::FrontendPipeline::parse(melon_file.string());

  {
    const auto summary =
      Melon::DiagnosticReporter::render_syntax(std::cerr, result, options);

    if (!result.success || summary.had_errors)
    {
      throw TibsError("melon: failed to parse '" + melon_file.string() + "'");
    }
  }

  //
  // Semantic analysis + graph + backend lowering (cmake validation passes).
  //
  result = Melon::FrontendPipeline::backend(std::move(result), "cmake");

  {
    const auto summary =
      Melon::DiagnosticReporter::render_semantic(std::cerr, result, options);

    if (!result.success || summary.had_errors)
    {
      throw TibsError("melon: failed to analyse '" + melon_file.string() + "'");
    }
  }

  //
  // Emit CMake from the backend graph.
  //
  Melon::CMakeBackend backend;
  std::ostringstream  stream;
  backend.emit(stream, result.backend_graph);

  Melon::DiagnosticReporter::render_list(std::cerr, backend.diagnostics(), result.source_manager,
                                         options);

  return stream.str();
}

} // namespace Tibs::Project
