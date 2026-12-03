#pragma once

#include <cstdint>
#include <filesystem>
#include <string>

namespace Tibs::Package
{

//
// A package found in a native package manager's local store (conan cache,
// vcpkg installed tree), for the `tibs cache list` native sections. Mirrors
// the tibs-side CacheEntry but without commit/usage — those are tibs cache
// concepts that do not exist natively.
//
struct NativeCacheEntry
{
  std::string           name;
  std::string           version; // conan ref version; empty for vcpkg ports
  std::filesystem::path path;    // package folder (conan) / triplet root (vcpkg)

  std::uintmax_t size = 0; // bytes on disk (computed live; best-effort for vcpkg)
};

} // namespace Tibs::Package
