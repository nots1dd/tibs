#pragma once

#include <filesystem>
#include <string>

namespace Tibs::Project
{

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
  [[nodiscard]] static auto transpile_cmake(const std::filesystem::path& melon_file) -> std::string;
};

} // namespace Tibs::Project
