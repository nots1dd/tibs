#pragma once

#include <string>
#include <vector>

#include <Tibs/Project/Manifest.hpp>
#include <Tibs/Project/Workspace.hpp>

namespace Tibs::Project
{

struct BuildOptions
{
  bool release = false;
};

//
// Drives a full build: melon transpile -> write CMakeLists.txt -> cmake
// configure -> cmake build. Phase 2 will inject the dependency prelude between
// transpile and configure. Throws TibsError on any failing step.
//
class BuildDriver
{
public:
  //
  // Configure + compile. Returns the path to the configured build directory.
  //
  static auto build(const Workspace& workspace, const Manifest& manifest,
                    const BuildOptions& options) -> void;

  //
  // build() then execute the project's primary executable, forwarding `args`.
  // Returns the program's exit code.
  //
  [[nodiscard]] static auto run(const Workspace& workspace, const Manifest& manifest,
                                const BuildOptions& options, const std::vector<std::string>& args)
    -> int;

  //
  // build() then run the project's tests via ctest. Returns ctest's exit code.
  //
  [[nodiscard]] static auto test(const Workspace& workspace, const Manifest& manifest,
                                 const BuildOptions& options) -> int;
};

} // namespace Tibs::Project
