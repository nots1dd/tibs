#pragma once

#include <set>
#include <string>

#include <Melon/CLI/CLIContext.hpp>

namespace Melon
{

//
// returns the set of backend identifiers the CLI is willing to dispatch on.
// kept in one place so the CLI validator and the runner's error path can't
// fall out of sync as new backends land.
//
auto available_backends() -> const std::set<std::string>&;

auto run_backend_command(const CLIContext& context) -> int;

} // namespace Melon
