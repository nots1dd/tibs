#pragma once

#include <filesystem>

namespace Tibs::Project
{

inline constexpr const char* kManifestName = "tibs.toml";
inline constexpr const char* kLockfileName = "tibs.lock";
inline constexpr const char* kBuildDirName = "build";

//
// Resolved on-disk locations for a single tibs project. All paths are absolute.
//
struct Workspace
{
  std::filesystem::path root;          // directory containing tibs.toml
  std::filesystem::path manifest_path; // root/tibs.toml
  std::filesystem::path lockfile_path; // root/tibs.lock
  std::filesystem::path build_dir;     // root/build

  //
  // Build a Workspace rooted at an explicit directory (no existence checks).
  //
  [[nodiscard]] static auto at(const std::filesystem::path& root) -> Workspace;

  //
  // Walk upward from `start` (default: current directory) looking for a
  // tibs.toml. Throws TibsError if none is found before the filesystem root.
  //
  [[nodiscard]] static auto discover(const std::filesystem::path& start = std::filesystem::current_path())
    -> Workspace;
};

} // namespace Tibs::Project
