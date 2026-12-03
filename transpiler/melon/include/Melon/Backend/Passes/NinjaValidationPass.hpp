#pragma once

#include <string>

#include <Melon/Backend/BackendValidationPass.hpp>

namespace Melon
{

//
// Validation pass run before NinjaBackend::emit. In v2 the configure step
// has already resolved options, conditions, and probes, so the Ninja subset
// covers almost everything. What remains:
//
//   * required system dependencies that pkg-config could not find are hard
//     errors (B005) — Ninja needs concrete flags and has no find_package.
//   * fetched dependencies that ship no melon.build of their own cannot be
//     folded into the Ninja graph (B003 warning) — their targets must come
//     from somewhere else.
//
// Raw blocks tagged for other backends are silently ignored by design and
// produce no diagnostic.
//

class NinjaValidationPass final : public BackendValidationPass
{
public:
  auto run(BackendGraph& graph) -> void override;
};

} // namespace Melon
