#include <Tibs/Package/GitSource.hpp>

#include <Tibs/Error.hpp>
#include <Tibs/Package/Cache.hpp>
#include <Tibs/Process.hpp>

namespace Tibs::Package
{

namespace
{

auto trim(const std::string& text) -> std::string
{
  const auto begin = text.find_first_not_of(" \t\r\n");

  if (begin == std::string::npos)
  {
    return {};
  }

  const auto end = text.find_last_not_of(" \t\r\n");

  return text.substr(begin, end - begin + 1);
}

//
// Resolve a tag/branch to its exact commit via the remote, without a local
// clone. Returns empty if the ref does not exist on the remote (caller then
// treats the ref as if it were already a commit hash).
//
auto resolve_remote_commit(const std::string& url, const std::string& ref) -> std::string
{
  const auto query = ref.empty() ? std::string("HEAD") : ref;

  const auto result = Process::capture({"git", "ls-remote", url, query});

  if (!result.ok())
  {
    throw TibsError("git ls-remote failed for '" + url + "' (is git installed and the URL valid?)");
  }

  const auto trimmed = trim(result.output);

  if (trimmed.empty())
  {
    return {};
  }

  // First token of the first line is the commit hash.
  return trimmed.substr(0, trimmed.find_first_of(" \t"));
}

} // namespace

auto GitSource::fetch(const std::string& url, const std::string& ref, const std::string& rev)
  -> GitCheckout
{
  //
  // Pin to an exact commit so the cache is content-addressed.
  //
  std::string commit = rev;

  if (commit.empty())
  {
    commit = resolve_remote_commit(url, ref);
  }

  if (commit.empty())
  {
    //
    // Ref was neither a remote tag/branch nor HEAD — assume the user passed a
    // raw commit hash as the ref.
    //
    commit = ref;
  }

  if (commit.empty())
  {
    throw TibsError("could not determine a commit for git dependency '" + url + "'");
  }

  const auto checkout = Cache::git_checkout_path(url, commit);

  //
  // Already cached: a non-empty checkout directory means a previous fetch
  // completed. (We key on commit, so the contents cannot drift.)
  //
  std::error_code ec;
  if (std::filesystem::exists(checkout / ".git", ec))
  {
    return {.path = checkout, .commit = commit};
  }

  std::filesystem::create_directories(checkout.parent_path(), ec);
  std::filesystem::remove_all(checkout, ec); // clear any partial checkout

  const auto label = url + " @ " + (ref.empty() ? commit.substr(0, 12) : ref);

  const auto clone =
    Process::run_with_progress({"git", "clone", "--quiet", url, checkout.string()}, std::nullopt,
                               "Fetching", label);

  if (!clone.ok())
  {
    const auto detail = trim(clone.output);

    throw TibsError("git clone failed for '" + url + "'" +
                    (detail.empty() ? "" : (":\n" + detail)));
  }

  if (!Process::run({"git", "-C", checkout.string(), "checkout", "--quiet", "--detach", commit},
                    std::nullopt, /*dim=*/true)
         .ok())
  {
    throw TibsError("git checkout of '" + commit + "' failed for '" + url + "'");
  }

  return {.path = checkout, .commit = commit};
}

} // namespace Tibs::Package
