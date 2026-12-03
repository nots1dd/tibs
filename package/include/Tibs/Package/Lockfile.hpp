#pragma once

#include <filesystem>
#include <vector>

#include <Tibs/Package/ResolvedDependency.hpp>

namespace Tibs::Package
{

//
// tibs.lock — the resolved, pinned dependency set. Deterministic: the same
// resolution always serialises to byte-identical TOML (entries sorted by name).
// Committed to version control so collaborators and CI reproduce exact pins.
//
class Lockfile
{
public:
  //
  // Serialise resolved deps to TOML text.
  //
  [[nodiscard]] static auto serialize(const std::vector<ResolvedDependency>& resolved)
    -> std::string;

  //
  // Write the lockfile for `resolved` to `path`.
  //
  static auto write(const std::filesystem::path& path,
                    const std::vector<ResolvedDependency>& resolved) -> void;

  //
  // Parse a previously-written lockfile back into the pinned dependency set.
  // Returns an empty vector when the file is absent or has no packages. Throws
  // TibsError when the file exists but is not valid TOML — the lockfile is the
  // source of truth for pinned builds, so corruption must not silently degrade
  // to a network re-resolve. Only the fields serialize() emits are populated
  // (name/kind/url/ref/rev/link); source_path is left empty (re-derived during
  // resolution). Used to short-circuit network resolution: an unchanged git dep
  // reuses its locked commit instead of re-running `git ls-remote`.
  //
  [[nodiscard]] static auto read(const std::filesystem::path& path)
    -> std::vector<ResolvedDependency>;
};

} // namespace Tibs::Package
