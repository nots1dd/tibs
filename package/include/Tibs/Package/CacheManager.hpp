#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace Tibs::Package
{

//
// A single third-party package stored in the global tibs cache. Combines the
// on-disk reality (path, size, whether it is a buildable CMake project) with the
// recorded metadata in cache/index.toml (provenance + which projects use it).
//
struct CacheEntry
{
  std::string           name;   // dependency name (from the index; slug if orphaned)
  std::string           url;    // git URL (empty for orphans the index never saw)
  std::string           ref;    // requested tag/branch
  std::string           commit; // exact commit (== checkout dir name)
  std::filesystem::path path;   // checkout location on disk

  std::uintmax_t size             = 0;     // bytes on disk (computed live)
  bool           on_disk          = false; // path actually exists
  bool           is_cmake_project = false; // has CMakeLists.txt → add_subdirectory-able
  std::int64_t   last_used        = 0;     // epoch seconds of the most recent resolve

  std::vector<std::string> consumers; // project roots that have referenced this entry
};

struct CacheRemoval
{
  std::string    name;
  std::uintmax_t freed = 0;
};

//
// Inventory + lifecycle for the global package cache (see package/README.md).
// Backs the `tibs cache` commands and the "prefer .tibs over system" resolution
// rule. All methods are static; state lives entirely in the cache directory.
//
class CacheManager
{
public:
  //
  // Every package known to the cache: the union of index.toml entries and any
  // checkout directories found on disk (orphans the index never recorded). Each
  // entry's size and flags are computed live. Sorted by name, then commit.
  //
  [[nodiscard]] static auto entries() -> std::vector<CacheEntry>;

  //
  // Total bytes occupied by the cache.
  //
  [[nodiscard]] static auto total_size() -> std::uintmax_t;

  //
  // Upsert the index entry for a freshly resolved git dependency, adding
  // `consumer` (a project root) to its usage set and bumping last_used. Cheap;
  // does not compute sizes.
  //
  static auto record(const std::string& name, const std::string& url, const std::string& ref,
                     const std::string& commit, const std::filesystem::path& path,
                     const std::string& consumer) -> void;

  //
  // Find a cached, on-disk, CMake-buildable package by dependency name. Used to
  // prefer a tibs-managed copy over a system find_package for the same name.
  // When several commits of the same package are cached, the most recently
  // used wins, so the choice is deterministic.
  //
  [[nodiscard]] static auto find_by_name(const std::string& name) -> std::optional<CacheEntry>;

  //
  // Find a cached package without deleting it, matched by dependency name,
  // slug, or a commit prefix. Used by `tibs cache remove` to discover matches
  // before deciding what to delete.
  //
  [[nodiscard]] static auto find(const std::string& query) -> std::optional<CacheEntry>;

  //
  // Delete one cached package, matched by dependency name, slug, or a commit
  // prefix. Returns what was freed, or nullopt when nothing matched.
  //
  static auto remove(const std::string& query) -> std::optional<CacheRemoval>;

  //
  // Delete the entire cache (all checkouts + the index). Returns bytes freed.
  //
  static auto clean() -> std::uintmax_t;

  //
  // Human-readable byte size, e.g. "12.3 MiB". Shared with the CLI.
  //
  [[nodiscard]] static auto human_size(std::uintmax_t bytes) -> std::string;

  //
  // Recursive on-disk byte count for a directory. Tolerant of races and
  // permission errors; a best-effort size is better than throwing from an
  // inventory command. Shared with the native-cache listings (conan/vcpkg).
  //
  [[nodiscard]] static auto directory_size(const std::filesystem::path& path) -> std::uintmax_t;
};

} // namespace Tibs::Package
