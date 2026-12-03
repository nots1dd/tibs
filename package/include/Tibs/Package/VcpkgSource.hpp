#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include <Tibs/Package/NativeCache.hpp>

namespace Tibs::Package
{

//
// Detects ports in a local vcpkg installation. Used when a dependency is
// explicitly declared with a vcpkg source: an already-installed port is wired
// from the vcpkg installed tree instead of relying on find_package.
//
class VcpkgSource
{
public:
  //
  // Whether a usable vcpkg installation is present on the system.
  //
  [[nodiscard]] static auto available() -> bool;

  //
  // Locate the installed tree (include/ + lib/) that contains port `name` and
  // return its root (<vcpkg>/installed/<triplet>). The vcpkg root comes from
  // $VCPKG_ROOT or the vcpkg executable on PATH; the triplet from
  // $VCPKG_DEFAULT_TRIPLET or a scan of the installed trees. Returns nullopt
  // when vcpkg is not found or the port is not installed.
  //
  [[nodiscard]] static auto find(const std::string& name) -> std::optional<std::filesystem::path>;

  //
  // Install port `name` via `vcpkg install`. Returns true on success.
  //
  static auto install(const std::string& name) -> bool;

  //
  // Every installed port with its triplet root and a best-effort on-disk size
  // (its share/ directory plus its matched libraries — the triplet tree is
  // shared, so a per-port size is approximate). Empty when vcpkg is absent.
  //
  [[nodiscard]] static auto entries() -> std::vector<NativeCacheEntry>;

  //
  // Remove port `name` from the installed tree via `vcpkg remove`. Returns
  // true on success.
  //
  static auto remove(const std::string& name) -> bool;

  //
  // The libraries in an installed tree that belong to a port, by stem
  // matching: the triplet lib/ directory is shared across all ports, and
  // ports carry no name→library metadata, so matches are name stems and
  // lib-trimmed variants (zlib's library is libz). Sorted for a deterministic
  // prelude.
  //
  [[nodiscard]] static auto detect_libraries(const std::filesystem::path& triplet_root,
                                             const std::string& name)
    -> std::vector<std::filesystem::path>;
};

} // namespace Tibs::Package
