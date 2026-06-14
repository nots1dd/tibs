#pragma once

#include <filesystem>
#include <vector>

#include <Tibs/Package/DependencySource.hpp>
#include <Tibs/Package/ResolvedDependency.hpp>

namespace Tibs::Package
{

//
// Turns a project's declared dependencies into a fully resolved, deduplicated,
// dependency-ordered list. Walks transitive tibs.toml manifests for source
// deps, fetches git deps into the cache, canonicalises path deps and records
// system/conan/vcpkg deps for the prelude. Detects cycles and conflicting pins.
//
class Resolver
{
public:
  //
  // Resolve `direct` (the root project's [dependencies]). `project_root`
  // anchors relative path dependencies. Returns deps in an order where every
  // dependency precedes the things that depend on it. Throws TibsError on
  // cycles, conflicting pins, missing path deps or fetch failures.
  //
  // `locked` carries the pins from a prior `tibs.lock` (see Lockfile::read).
  // When a git dependency's spec (url + requested ref) is unchanged from its
  // lock entry, its recorded commit is reused directly, skipping the
  // `git ls-remote` network round-trip. Pass an empty vector to force a fresh
  // network re-resolve (what `tibs update` does).
  //
  [[nodiscard]] static auto resolve(const std::vector<DependencySpec>& direct,
                                    const std::filesystem::path& project_root,
                                    const std::vector<ResolvedDependency>& locked = {})
    -> std::vector<ResolvedDependency>;
};

} // namespace Tibs::Package
