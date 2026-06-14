#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace Tibs::Process
{

struct Result
{
  int         exit_code = -1;
  std::string output; // captured stdout (capture() only; empty for run())

  [[nodiscard]] auto ok() const -> bool { return exit_code == 0; }
};

//
// Run `args` (argv[0] is the program; resolved via PATH) with stdio inherited
// from the parent so the child's output streams straight through. Optionally
// runs inside `cwd`. Returns the child's exit code; -1 if it could not be
// spawned. Arguments are passed directly to execvp — no shell, no quoting
// pitfalls.
//
// When `dim` is set (and colour is enabled), the child's streamed output is
// tinted dark gray so build-tool chatter (cmake, ninja, git) is visually
// de-emphasised against tibs' own status lines and melon's diagnostics. The
// text still streams live and remains fully readable/redirectable.
//
auto run(const std::vector<std::string>& args,
         const std::optional<std::filesystem::path>& cwd = std::nullopt, bool dim = false)
  -> Result;

//
// Like run() but captures the child's stdout into Result::output (stderr still
// flows to the parent). Used for short queries such as `git rev-parse`.
//
auto capture(const std::vector<std::string>& args,
             const std::optional<std::filesystem::path>& cwd = std::nullopt) -> Result;

//
// Run a long task (a git clone) behind an animated status line:
//
//     │ ⠹ Fetching    <detail>  (3.2s)
//
// rendered to stderr and refreshed in place while the child runs. The child's
// stdout+stderr are captured (into Result::output) rather than streamed, so the
// spinner stays clean; on failure the caller can surface that output. On a
// non-TTY stderr (pipe/CI) there is nothing to animate, so it prints a single
// static status line and streams the child's output dimmed instead.
//
// `verb`/`detail` are the status text; the verb is column-aligned and coloured
// like Console::status. The final status line is left on screen on success.
//
auto run_with_progress(const std::vector<std::string>& args,
                       const std::optional<std::filesystem::path>& cwd, std::string_view verb,
                       std::string_view detail) -> Result;

} // namespace Tibs::Process
