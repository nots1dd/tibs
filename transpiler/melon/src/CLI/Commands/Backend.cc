#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <set>
#include <string>

#include <Melon/Backend/Backend.hpp>
#include <Melon/Backend/Backends/CMakeBackend.hpp>
#include <Melon/Backend/Backends/NinjaBackend.hpp>

#include <Melon/CLI/Commands/Backend.hpp>
#include <Melon/CLI/DiagnosticReporter.hpp>
#include <Melon/CLI/FrontendPipeline.hpp>

namespace Melon
{

auto available_backends() -> const std::set<std::string>&
{
  static const std::set<std::string> backends{"cmake", "ninja"};

  return backends;
}

namespace
{

//
// returns the backend impl for the given name, or nullptr if the name is not
// known. validation happens at the CLI layer (CLI::IsMember{available_backends()})
// so reaching the nullptr branch implies someone bypassed the parser.
//
auto make_backend(const std::string& name) -> std::unique_ptr<Backend>
{
  if (name == "cmake")
  {
    return std::make_unique<CMakeBackend>();
  }

  if (name == "ninja")
  {
    return std::make_unique<NinjaBackend>();
  }

  return nullptr;
}

} // namespace

auto run_backend_command(const CLIContext& context)

  -> int
{
  auto backend = make_backend(context.backend_name);

  if (!backend)
  {
    std::cerr << "melon: unknown backend '" << context.backend_name << "' (available:";

    for (const auto& name : available_backends())
    {
      std::cerr << ' ' << name;
    }

    std::cerr << ")\n";

    return 2;
  }

  auto result = FrontendPipeline::parse(context.filepath);

  {
    const auto summary = DiagnosticReporter::render_syntax(std::cerr, result, context.render_options,
                                                           context.diagnostic_filter);

    if (!result.success || summary.had_errors)
    {
      return 1;
    }
  }

  result = FrontendPipeline::backend(std::move(result), context.backend_name, context.configure);

  //
  // transpile-time messages print after a successful configure
  //

  for (const auto& message : result.build_graph.messages)
  {
    std::cerr << "message: " << message << '\n';
  }

  {
    const auto summary =
      DiagnosticReporter::render_semantic(std::cerr, result, context.render_options,
                                          context.diagnostic_filter);

    if (!result.success || summary.had_errors)
    {
      return 1;
    }
  }

  //
  // helper: render any diagnostics the backend itself emits (e.g. NinjaBackend's
  // B003 "no equivalent for ..." warnings). These come back from backend->
  // diagnostics() after emit() returns. Honoured by --suppress / --Werror like
  // every other diagnostic stream.
  //

  auto render_backend_diags = [&]() -> bool
  {
    const auto summary = DiagnosticReporter::render_list(
      std::cerr, backend->diagnostics(), result.source_manager, context.render_options,
      context.diagnostic_filter);

    return summary.had_errors;
  };

  //
  // backend emitter
  //

  if (context.output_path.empty())
  {
    backend->emit(std::cout, result.backend_graph);

    return render_backend_diags() ? 1 : 0;
  }

  //
  // ensure the parent directory exists so callers can write to nested paths
  // without an explicit mkdir.
  //

  const std::filesystem::path output{context.output_path};

  if (output.has_parent_path())
  {
    std::error_code ec;

    std::filesystem::create_directories(output.parent_path(), ec);

    if (ec)
    {
      std::cerr << "melon: failed to create output directory '" << output.parent_path().string()
                << "': " << ec.message() << '\n';

      return 1;
    }
  }

  std::ofstream stream(output);

  if (!stream)
  {
    std::cerr << "melon: failed to open '" << context.output_path << "' for writing\n";

    return 1;
  }

  backend->emit(stream, result.backend_graph);

  if (!stream)
  {
    std::cerr << "melon: write failure on '" << context.output_path << "'\n";

    return 1;
  }

  std::cerr << "melon: wrote " << context.output_path << '\n';

  return render_backend_diags() ? 1 : 0;
}

} // namespace Melon
