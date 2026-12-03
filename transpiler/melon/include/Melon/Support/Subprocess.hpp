#pragma once

#include <string>

namespace Melon
{

struct SubprocessResult
{
  int exit_code = -1;

  std::string output;
};

//
// run a shell command, capturing stdout. stderr is discarded (probes are
// quiet by design). This is a thin popen wrapper used by the configure
// step's probing machinery — compiler detection, feature checks, pkg-config,
// git fetches.
//

[[nodiscard]]
auto run_subprocess(const std::string& command) -> SubprocessResult;

} // namespace Melon
