#pragma once

#include <string>

#include <Melon/Diagnostics/DiagnosticFilter.hpp>
#include <Melon/Diagnostics/DiagnosticRenderOptions.hpp>
#include <Melon/Eval/ConfigContext.hpp>

namespace Melon
{

struct CLIContext
{
    std::string filepath;

    DiagnosticRenderOptions render_options;

    //
    // diagnostic filtering policy assembled from --suppress / --Werror /
    // --no-warnings / --no-notes. Applied uniformly by DiagnosticReporter
    // before rendering anything.
    //
    DiagnosticFilter diagnostic_filter;

    //
    // backend subcommand only: selects which backend emits the build files.
    // currently only "cmake" is wired; unknown values are rejected by the
    // CLI11 validator before reaching the runner.
    //
    std::string backend_name = "cmake";

    //
    // backend subcommand only: when non-empty, the generated build output
    // is written to this path instead of stdout.
    //
    std::string output_path;

    //
    // configure-step settings: -D option overrides plus --compiler /
    // --host-os / --host-arch overrides. Wired on the backend and graph
    // subcommands.
    //
    ConfigureSettings configure;

    //
    // when true, the CLI prints a pipeline profile (per-stage wall time +
    // memory) on completion. wired from the global --profile flag.
    //
    bool profile = false;

    //
    // explain subcommand only: the diagnostic code argument (e.g. "S002").
    //
    std::string explain_code;
};

}
