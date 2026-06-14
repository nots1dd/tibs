#pragma once

#include <filesystem>
#include <string>

namespace Tibs::Package
{

//
// The global tibs home — a shared, cross-project store for fetched git
// dependencies (Cargo's ~/.cargo equivalent). Rooted at $TIBS_HOME, falling
// back to ~/.tibs. Source checkouts are keyed by resolved commit so identical
// pins are fetched exactly once and reused across every project on the machine.
//
class Cache
{
public:
  [[nodiscard]] static auto home() -> std::filesystem::path;

  //
  // Root of the git checkout store: <home>/cache/git.
  //
  [[nodiscard]] static auto git_root() -> std::filesystem::path;

  //
  // The cache metadata index: <home>/cache/index.toml. Records provenance
  // (url/ref/commit) and usage (which projects reference each checkout) that
  // cannot be recovered from the content-addressed directory layout alone.
  //
  [[nodiscard]] static auto index_path() -> std::filesystem::path;

  //
  // Directory a given (url, commit) pair checks out to:
  //   <git_root>/<url-slug>/<commit>
  // Deterministic and collision-resistant; the slug keeps it human-readable.
  //
  [[nodiscard]] static auto git_checkout_path(const std::string& url, const std::string& commit)
    -> std::filesystem::path;
};

} // namespace Tibs::Package
