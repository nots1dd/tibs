#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>

namespace Tibs::Project
{

//
// Project-level defaults carried from tibs.toml into the transpile. They only
// fill gaps — an explicit declaration in build.melon always wins, so the
// user-owned build file stays authoritative where it speaks.
//
struct TranspileDefaults
{
  //
  // Default C++ standard (from the manifest's cpp_standard) applied to targets
  // that do not declare cpp_std themselves in build.melon.
  //
  std::optional<std::int64_t> cpp_standard;
};

//
// Thin wrapper over the melon frontend (linked from melon_core). Runs a
// .melon build-graph file through parse -> semantic -> backend lowering and
// returns the emitted CMake text. Diagnostics are rendered to stderr through
// melon's own DiagnosticReporter so tibs output is identical to `melon backend`.
//
// Throws TibsError if any stage reports errors.
//
class MelonDriver
{
public:
  [[nodiscard]] static auto transpile_cmake(const std::filesystem::path& melon_file,
                                            const TranspileDefaults& defaults = {})
    -> std::string;
};

} // namespace Tibs::Project
