#pragma once

#include <Melon/CLI/CLIContext.hpp>

namespace Melon
{

//
// `melon explain CODE` — prints the title and description of a diagnostic
// code (e.g. "S002"). The argument lives on context.explain_code, not on
// context.filepath, because the positional is `code` rather than a file
// path. Returns 0 on success, 2 on an unknown code.
//

auto run_explain_command(const CLIContext& context) -> int;

} // namespace Melon
