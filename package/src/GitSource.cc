#include <Tibs/Package/GitSource.hpp>

#include <sstream>
#include <vector>

#include <Tibs/Error.hpp>
#include <Tibs/Package/Cache.hpp>
#include <Tibs/Process.hpp>

namespace Tibs::Package
{

namespace
{

struct RemoteRef
{
  std::string commit; // first column of an ls-remote line
  std::string name;   // full ref name (second column)
};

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
// clone. The full ref list is matched client-side so the disambiguation rules
// are exact (ls-remote's own pattern matching is a loose suffix match, and its
// line order would pin an annotated tag's *tag object* rather than the commit
// it points to). Returns empty if the ref does not exist on the remote (the
// caller then treats the ref as if it were already a commit hash).
//
// Priority for a non-empty ref, mirroring what users mean by "pin this tag":
//
//   1. refs/tags/<ref>^{}   — the peeled commit of an annotated tag
//   2. refs/tags/<ref>      — a lightweight tag (the commit itself)
//   3. refs/heads/<ref>     — a branch head
//
auto resolve_remote_commit(const std::string& url, const std::string& ref) -> std::string
{
  const auto result = Process::capture({"git", "ls-remote", url});

  if (!result.ok())
  {
    throw TibsError("git ls-remote failed for '" + url + "' (is git installed and the URL valid?)");
  }

  std::vector<RemoteRef> remote_refs;

  std::istringstream lines(result.output);
  std::string        line;

  while (std::getline(lines, line))
  {
    const auto trimmed = trim(line);

    if (trimmed.empty())
    {
      continue;
    }

    const auto separator = trimmed.find_first_of(" \t");

    if (separator == std::string::npos)
    {
      continue;
    }

    remote_refs.push_back(
      {.commit = trimmed.substr(0, separator), .name = trim(trimmed.substr(separator + 1))});
  }

  const auto find_ref = [&](const std::string& name) -> std::string
  {
    for (const auto& remote : remote_refs)
    {
      if (remote.name == name)
      {
        return remote.commit;
      }
    }

    return {};
  };

  if (ref.empty())
  {
    return find_ref("HEAD");
  }

  const std::string tag = "refs/tags/" + ref;

  for (const std::string& candidate : {tag + "^{}", tag, "refs/heads/" + ref})
  {
    if (const auto commit = find_ref(candidate); !commit.empty())
    {
      return commit;
    }
  }

  return {};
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
