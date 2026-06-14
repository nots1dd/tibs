#pragma once

#include <Melon/Graph/GraphPass.hpp>

namespace Melon
{

//
// Resolves glob patterns in target `sources` lists into the concrete file
// paths they match on disk. Runs after GraphNormalizationPass (so the
// patterns are already absolute) and before FilesystemValidationPass (so
// the existence check sees the expanded list rather than the pattern).
//
// Per-backend independence is the point: by the time any backend sees the
// graph, every source is a concrete file path. CMakeBackend never emits
// `file(GLOB)` and NinjaBackend never emits wildcard rules — the resolved
// list is identical regardless of the eventual output format. Adding a new
// backend tomorrow does not change which files get compiled.
//
// Patterns that resolve to zero files produce a `G006 NoGlobMatch` Warning
// (Warning, not Error, because empty matches are sometimes intentional —
// platform-gated source sets, for instance). `--Werror` upgrades them.
//

class GlobExpansionPass final : public GraphPass
{
public:
  auto run(BuildGraph& graph) -> void override;
};

} // namespace Melon
