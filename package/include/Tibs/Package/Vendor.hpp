#pragma once

#include <cstddef>
#include <filesystem>
#include <vector>

#include <Tibs/Package/ResolvedDependency.hpp>

namespace Tibs::Package
{

//
// Opt-in in-tree vendoring (the second half of the "hybrid" model). Copies
// resolved source dependencies from the global cache into <root>/deps/<name>
// so the project builds offline / air-gapped and the exact sources are
// committable. Cache-backed builds remain the default; vendoring only takes
// effect once the user runs `tibs vendor`.
//
class Vendor
{
public:
  static constexpr const char* kDir = "deps";

  //
  // Copy each source dependency (git/path) into <root>/deps/<name>, stripping
  // any .git metadata. Returns the number of deps materialised.
  //
  static auto materialize(const std::filesystem::path& root,
                          const std::vector<ResolvedDependency>& resolved) -> std::size_t;
};

} // namespace Tibs::Package
