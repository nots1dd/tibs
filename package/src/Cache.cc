#include <Tibs/Package/Cache.hpp>

#include <cstdlib>

namespace Tibs::Package
{

namespace
{

//
// Turn a repository URL into a filesystem-safe, human-readable slug. Strips a
// trailing ".git" and a scheme, and replaces every non [A-Za-z0-9._-] byte with
// '_'. Not reversible — uniqueness comes from the commit component appended by
// the caller — but readable enough to navigate the cache by hand.
//
auto slugify(const std::string& url) -> std::string
{
  std::string trimmed = url;

  if (const auto scheme = trimmed.find("://"); scheme != std::string::npos)
  {
    trimmed = trimmed.substr(scheme + 3);
  }

  if (trimmed.size() > 4 && trimmed.compare(trimmed.size() - 4, 4, ".git") == 0)
  {
    trimmed = trimmed.substr(0, trimmed.size() - 4);
  }

  std::string slug;
  slug.reserve(trimmed.size());

  for (const char character : trimmed)
  {
    const bool keep = (character >= 'A' && character <= 'Z') ||
                      (character >= 'a' && character <= 'z') ||
                      (character >= '0' && character <= '9') || character == '.' ||
                      character == '_' || character == '-';

    slug.push_back(keep ? character : '_');
  }

  return slug;
}

} // namespace

auto Cache::home() -> std::filesystem::path
{
  if (const char* explicit_home = std::getenv("TIBS_HOME"); explicit_home != nullptr &&
                                                            explicit_home[0] != '\0')
  {
    return std::filesystem::path(explicit_home);
  }

  if (const char* home = std::getenv("HOME"); home != nullptr && home[0] != '\0')
  {
    return std::filesystem::path(home) / ".tibs";
  }

  return std::filesystem::current_path() / ".tibs";
}

auto Cache::git_root() -> std::filesystem::path { return home() / "cache" / "git"; }

auto Cache::index_path() -> std::filesystem::path { return home() / "cache" / "index.toml"; }

auto Cache::git_checkout_path(const std::string& url, const std::string& commit)
  -> std::filesystem::path
{
  return git_root() / slugify(url) / commit;
}

} // namespace Tibs::Package
