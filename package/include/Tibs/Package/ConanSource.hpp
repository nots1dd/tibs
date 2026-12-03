#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include <Tibs/Package/NativeCache.hpp>

namespace Tibs::Package
{

//
// Detects packages in the local Conan cache (Conan 2.x). Used when a
// dependency is explicitly declared with a conan source: the native cache is
// consulted before falling back to find_package, so a package the user
// already has locally is used directly without a conan install step.
//
class ConanSource
{
public:
  //
  // Whether the conan executable is present on the system.
  //
  [[nodiscard]] static auto available() -> bool;

  //
  // The conan cache home (via `conan config home`, falling back to
  // ~/.conan2). For the cache listing header.
  //
  [[nodiscard]] static auto home() -> std::filesystem::path;

  //
  // Locate `ref` in the local conan cache and return its package folder
  // (with include/ and lib/ subdirectories). `ref` may be a full reference
  // ("zlib/1.3.1") or a bare name ("zlib") — in the latter case the newest
  // cached version is used. Returns nullopt when conan is not installed or
  // the package is not in the cache.
  //
  [[nodiscard]] static auto find(const std::string& ref) -> std::optional<std::filesystem::path>;

  //
  // Install `ref` into the local cache via `conan install --build=missing`.
  // A bare name is installed as the "any version" range, so conan picks the
  // newest available. Returns true on success.
  //
  static auto install(const std::string& ref) -> bool;

  //
  // Every package in the local cache with its package folder and on-disk
  // size, sorted by name then version. Empty when conan is not installed.
  //
  [[nodiscard]] static auto entries() -> std::vector<NativeCacheEntry>;

  //
  // Remove `ref` from the local cache via `conan remove`. A bare name removes
  // every cached version of that package. Returns true on success.
  //
  static auto remove(const std::string& ref) -> bool;

  //
  // All libraries in a conan package folder (lib/ and lib64/; the folder is
  // private to the package, so everything in it belongs to it). Sorted for a
  // deterministic prelude.
  //
  [[nodiscard]] static auto detect_libraries(const std::filesystem::path& package_folder)
    -> std::vector<std::filesystem::path>;
};

} // namespace Tibs::Package
