#pragma once

#include <Tibs/Project/Workspace.hpp>

namespace Tibs::Project
{

//
// Thin wrappers over clang-format / clang-tidy. They operate on the C/C++
// sources under the project's src/ and include/ trees. The repo's existing
// .clang-format / .clang-tidy (if any) govern style; tibs only invokes the
// tools. Returns the tool's exit code.
//
class Format
{
public:
  //
  // Run clang-format -i over all project sources.
  //
  [[nodiscard]] static auto format(const Workspace& workspace) -> int;

  //
  // Run clang-tidy over all project sources, using build/compile_commands.json
  // for the compilation database when present.
  //
  [[nodiscard]] static auto lint(const Workspace& workspace) -> int;
};

} // namespace Tibs::Project
