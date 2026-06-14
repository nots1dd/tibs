#pragma once

#include <Tibs/Project/Workspace.hpp>

namespace Tibs::Project
{

//
// The "death" end of the lifecycle. clean() is the routine reset (drop the
// build tree); destroy() removes every tibs-generated artifact, leaving only
// the hand-authored sources (tibs.toml, build.melon, src/).
//
class Lifecycle
{
public:
  //
  // Remove the build directory. No-op if it does not exist.
  //
  static auto clean(const Workspace& workspace) -> void;

  //
  // Remove build/, the generated CMakeLists.txt, tibs.lock, the _tibs prelude
  // directory and any vendored deps/. Leaves the manifest and sources intact.
  //
  static auto destroy(const Workspace& workspace) -> void;
};

} // namespace Tibs::Project
