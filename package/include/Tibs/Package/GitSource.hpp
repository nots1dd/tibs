#pragma once

#include <filesystem>
#include <string>

namespace Tibs::Package
{

struct GitCheckout
{
  std::filesystem::path path;   // local checkout in the cache
  std::string           commit; // exact resolved commit hash
};

//
// Fetches git dependencies into the shared cache. Resolution is two-step:
// the requested ref/rev is first pinned to an exact commit (so the cache key is
// content-addressed), then checked out once. Subsequent requests for the same
// commit are served straight from the cache.
//
class GitSource
{
public:
  //
  // Ensure (url @ commit-of(ref|rev)) is present in the cache and return its
  // path + resolved commit.
  //   - rev (if non-empty) pins an exact commit and wins over ref.
  //   - ref is a tag or branch resolved via `git ls-remote`.
  //   - if both are empty, the remote's default HEAD is used.
  // Throws TibsError on any git failure.
  //
  [[nodiscard]] static auto fetch(const std::string& url, const std::string& ref,
                                  const std::string& rev) -> GitCheckout;
};

} // namespace Tibs::Package
