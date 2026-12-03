#include <Melon/CLI/CLIApplication.hpp>

#include <array>
#include <functional>
#include <iostream>
#include <memory>
#include <string>
#include <string_view>

#include <CLI/CLI.hpp>

#include <Melon/CLI/About.hpp>
#include <Melon/CLI/CLIContext.hpp>
#include <Melon/CLI/CLIFormatter.hpp>

#include <Melon/CLI/Commands/AST.hpp>
#include <Melon/CLI/Commands/ASTJson.hpp>
#include <Melon/CLI/Commands/Backend.hpp>
#include <Melon/CLI/Commands/Explain.hpp>
#include <Melon/CLI/Commands/Graph.hpp>
#include <Melon/CLI/Commands/Lex.hpp>
#include <Melon/CLI/Commands/Parse.hpp>
#include <Melon/CLI/Commands/Sema.hpp>

#include <Melon/Diagnostics/DiagnosticFilter.hpp>
#include <Melon/Diagnostics/DiagnosticRenderOptions.hpp>
#include <Melon/Support/PipelineProfiler.hpp>

#include <vector>

namespace Melon
{

namespace
{

//
// subcommand spec: name, help description, runner. The runner reads from a
// CLIContext that the application builds after parsing. Per-subcommand extra
// options (only backend has them) are wired inline in build_app().
//

struct Subcommand
{
  const char* name;

  const char* description;

  std::function<int(const CLIContext&)> runner;
};

auto subcommand_table() -> std::array<Subcommand, 8>
{
  return {{
    {.name = "lex", .description = "Lex a melon source file", .runner = &run_lex_command},
    {.name = "parse", .description = "Parse a melon source file", .runner = &run_parse_command},
    {.name = "ast", .description = "Print AST for a melon source file", .runner = &run_ast_command},
    {.name = "ast-json", .description = "Dump AST as JSON", .runner = &run_ast_json_command},
    {.name = "sema", .description = "Run semantic analysis", .runner = &run_sema_command},
    {.name        = "graph",
     .description = "Print the lowered semantic build graph",
     .runner      = &run_graph_command},
    {.name        = "backend",
     .description = "Generate backend build files",
     .runner      = &run_backend_command},
    {.name        = "explain",
     .description = "Print the description of a diagnostic code (e.g. melon explain S002)",
     .runner      = &run_explain_command},
  }};
}

} // namespace

auto CLIApplication::run(int argc, char** argv) -> int
{
  CLI::App app{std::string{About::kProjectTagline}, std::string{About::kProjectName}};

  auto formatter = std::make_shared<CLIFormatter>();

  app.formatter(formatter);

  //
  // pre-scan for presentation-only flags that must take effect before CLI11
  // starts parsing. --help is processed eagerly by CLI11 (the rest of argv
  // is ignored once the help exception fires), so a normal add_flag would
  // arrive too late to influence the help screen.
  //

  for (int i = 1; i < argc; ++i)
  {
    const std::string_view arg{argv[i]};

    if (arg == "--no-banner")
    {
      formatter->set_show_banner(false);
    }
  }

  app.set_version_flag("--version,-V", About::version_line(), "Print the melon version and exit");

  app.require_subcommand(1);

  //
  // global flags
  //

  bool no_color = false;

  bool ascii_only = false;

  bool profile = false;

  app.add_flag("--no-color", no_color, "Disable ANSI colors in diagnostics and help");

  app.add_flag("--ascii", ascii_only, "Disable Unicode rendering in diagnostics and help");

  //
  // --no-banner is wired here only so CLI11 lists it in the help output and
  // accepts it without complaint; the actual effect happens in the pre-scan
  // above. The bool itself is intentionally discarded.
  //

  bool no_banner_unused = false;

  app.add_flag("--no-banner", no_banner_unused, "Suppress the project banner in --help output");

  app.add_flag("--profile", profile,
               "Print per-stage timing and memory diagnostics for the pipeline");

  //
  // diagnostic-control flags. Each maps onto a DiagnosticFilter field that
  // every command applies before rendering. `--suppress CODE` is repeatable
  // and accepts the textual code (e.g. S002) — invalid codes are reported
  // after parsing so unknown codes surface immediately.
  //

  std::vector<std::string> suppress_codes;

  bool warnings_as_errors = false;

  bool no_warnings = false;

  bool no_notes = false;

  //
  // `--suppress` takes a single CODE per occurrence (not take_all) so the
  // file positional after it is not consumed. Users can repeat the flag to
  // silence multiple codes: `--suppress S002 --suppress P001 file.melon`.
  //

  app.add_option("--suppress,-W", suppress_codes,
                 "Suppress diagnostics with the given code (e.g. --suppress S002). Repeat to "
                 "silence multiple codes.");

  app.add_flag("--Werror,--warnings-as-errors", warnings_as_errors,
               "Treat all Warning diagnostics as Errors");

  app.add_flag("--no-warnings", no_warnings, "Hide every Warning-severity diagnostic");

  app.add_flag("--no-notes", no_notes, "Hide every Note-severity diagnostic");

  //
  // subcommand wiring: every command takes a positional `file` (or `code` for
  // `explain`); backend adds --name (selector) and -o/--output (path).
  //

  auto table = subcommand_table();

  std::array<CLI::App*, 8> apps{};

  std::array<std::string, 8> positionals{};

  std::string backend_name = "cmake";

  std::string backend_output;

  //
  // configure-step overrides for graph/backend: -Dname=value plus toolchain
  // and host overrides.
  //

  std::vector<std::string> defines;

  std::string compiler;

  std::string host_os;

  std::string host_arch;

  for (std::size_t i = 0; i < table.size(); ++i)
  {
    auto* sub = app.add_subcommand(table[i].name, table[i].description);

    //
    // fallthrough lets `melon backend --Werror foo.melon` parse the same as
    // `melon --Werror backend foo.melon`; without it, CLI11 rejects global
    // flags placed after the subcommand name as unrecognised.
    //

    sub->fallthrough();

    const auto name = std::string{table[i].name};

    if (name == "explain")
    {
      sub->add_option("code", positionals[i],
                      "Diagnostic code to explain (e.g. S002, P001)")
        ->required();
    }
    else
    {
      sub->add_option("file", positionals[i], "Path to the melon source file")
        ->required()
        ->check(CLI::ExistingFile);
    }

    if (name == "backend")
    {
      sub->add_option("--name,-b,--backend", backend_name, "Backend to emit (default: cmake)")
        ->capture_default_str()
        ->check(CLI::IsMember{available_backends()});

      sub->add_option("-o,--output", backend_output,
                      "Write the generated build file to this path instead of stdout");
    }

    if (name == "backend" || name == "graph")
    {
      sub->add_option("-D", defines,
                      "Override an option: -Dname=value. Repeatable; type-checked against the "
                      "option's declaration.");

      sub->add_option("--compiler", compiler,
                      "Compiler id or path used for feature checks and compiler.* facts "
                      "(default: $CXX, then c++)");

      sub->add_option("--host-os", host_os,
                      "Override host.os (linux, macos, windows) for cross builds");

      sub->add_option("--host-arch", host_arch,
                      "Override host.arch (x86_64, arm64, ...) for cross builds");
    }

    apps[i] = sub;
  }

  //
  // CLI11_PARSE expands to a return-on-error macro that calls app.exit() — it
  // returns a non-zero exit code (CLI11 uses values like 105 for usage errors,
  // which is fine for callers since we propagate it verbatim).
  //

  CLI11_PARSE(app, argc, argv);

  if (profile)
  {
    PipelineProfiler::instance().enable();
  }

  const DiagnosticRenderOptions render_options{
    .color            = !no_color,
    .unicode          = !ascii_only,
    .show_error_codes = true,
    .show_fixits      = true,
  };

  DiagnosticFilter filter;

  filter.warnings_as_errors = warnings_as_errors;

  filter.hide_warnings = no_warnings;

  filter.hide_notes = no_notes;

  for (const auto& spec : suppress_codes)
  {
    if (auto code = DiagnosticFilter::parse_code(spec))
    {
      filter.suppressed.insert(*code);
    }
    else
    {
      std::cerr << "melon: unknown diagnostic code '" << spec
                << "' (run `melon explain CODE` for the list)\n";

      return 2;
    }
  }

  int exit_code = 0;

  //
  // parse -D overrides into (name, value) pairs; a missing '=' is a CLI
  // usage error.
  //

  ConfigureSettings configure;

  for (const auto& define : defines)
  {
    const auto equal = define.find('=');

    if (equal == std::string::npos || equal == 0)
    {
      std::cerr << "melon: invalid -D override '" << define << "' (expected -Dname=value)\n";

      return 2;
    }

    configure.option_overrides.emplace_back(define.substr(0, equal), define.substr(equal + 1));
  }

  if (!compiler.empty())
  {
    configure.compiler = compiler;
  }

  if (!host_os.empty())
  {
    configure.host_os = host_os;
  }

  if (!host_arch.empty())
  {
    configure.host_arch = host_arch;
  }

  for (std::size_t i = 0; i < table.size(); ++i)
  {
    if (!*apps[i])
    {
      continue;
    }

    const auto name = std::string{table[i].name};

    CLIContext context{
      .filepath          = name == "explain" ? std::string{} : positionals[i],
      .render_options    = render_options,
      .diagnostic_filter = filter,
      .backend_name      = backend_name,
      .output_path       = backend_output,
      .configure         = configure,
      .profile           = profile,
      .explain_code      = name == "explain" ? positionals[i] : std::string{},
    };

    exit_code = table[i].runner(context);

    break;
  }

  if (profile)
  {
    PipelineProfiler::instance().report(std::cerr, !no_color);
  }

  return exit_code;
}

} // namespace Melon
