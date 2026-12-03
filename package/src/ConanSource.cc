#include <Tibs/Package/ConanSource.hpp>

#include <algorithm>
#include <cstdlib>
#include <sstream>
#include <vector>

#include <unistd.h>

#include <Tibs/Package/CacheManager.hpp>
#include <Tibs/Package/LibraryScan.hpp>
#include <Tibs/Package/Strings.hpp>
#include <Tibs/Process.hpp>

namespace Tibs::Package
{

namespace
{

//
// Run a conan subcommand and return its stdout, or an empty string when conan
// is missing or the command failed. Detection is best-effort — callers fall
// back to find_package when this yields nothing.
//
auto conan_output(const std::vector<std::string>& args) -> std::string
{
  const auto result = Process::capture(args);

  return result.ok() ? result.output : std::string{};
}

//
// Collect the refs (`name/version` lines) from `conan list <pattern>` output.
// Ref lines are the indented entries under the cache header; they contain a
// slash and no whitespace.
//
auto refs_from_list(const std::string& output) -> std::vector<std::string>
{
  std::vector<std::string> refs;

  std::istringstream lines(output);
  std::string        line;

  while (std::getline(lines, line))
  {
    const auto text = trim(line);

    if (text.find('/') != std::string::npos && text.find(' ') == std::string::npos)
    {
      refs.push_back(text);
    }
  }

  return refs;
}

//
// The first package id from `conan list <ref>:*` output: the line directly
// under the "packages" header inside the revisions block.
//
auto first_package_id(const std::string& output) -> std::string
{
  std::istringstream lines(output);
  std::string        line;
  bool               in_packages = false;

  while (std::getline(lines, line))
  {
    const auto text = trim(line);

    if (in_packages && !text.empty())
    {
      return text;
    }

    if (text == "packages")
    {
      in_packages = true;
    }
  }

  return {};
}

} // namespace

auto ConanSource::available() -> bool
{
  return Process::capture({"conan", "--version"}).ok();
}

auto ConanSource::home() -> std::filesystem::path
{
  const auto config = trim(conan_output({"conan", "config", "home"}));

  std::error_code ec;

  if (!config.empty() && std::filesystem::is_directory(config, ec))
  {
    return std::filesystem::path(config);
  }

  if (const char* home = std::getenv("HOME"); home != nullptr && home[0] != '\0')
  {
    return std::filesystem::path(home) / ".conan2";
  }

  return {};
}

auto ConanSource::find(const std::string& ref) -> std::optional<std::filesystem::path>
{
  //
  // A bare name ("zlib") becomes a wildcard pattern so any cached version
  // matches; the lexicographically greatest ref is taken as the newest.
  //
  const bool explicit_ref = ref.find('/') != std::string::npos;

  const auto refs = conan_output({"conan", "list", explicit_ref ? ref : (ref + "/*")});

  auto candidates = refs_from_list(refs);

  if (explicit_ref)
  {
    candidates.erase(std::remove_if(candidates.begin(), candidates.end(),
                                    [&](const auto& candidate) { return candidate != ref; }),
                     candidates.end());
  }

  if (candidates.empty())
  {
    return std::nullopt;
  }

  const std::string chosen = *std::max_element(candidates.begin(), candidates.end());

  const auto package_id = first_package_id(conan_output({"conan", "list", chosen + ":*"}));

  if (package_id.empty())
  {
    return std::nullopt;
  }

  const auto folder = trim(conan_output({"conan", "cache", "path", chosen + ":" + package_id}));

  std::error_code ec;

  if (folder.empty() || !std::filesystem::is_directory(folder, ec))
  {
    return std::nullopt;
  }

  return std::filesystem::path(folder);
}

auto ConanSource::install(const std::string& ref) -> bool
{
  //
  // A bare name has no version, which conan requires — the "any version" range
  // lets it pick the newest available (remote, then local cache).
  //
  const std::string requirement =
    ref.find('/') == std::string::npos ? ref + "/[*]" : ref;

  //
  // conan writes its aggregated env scripts (conanbuild.sh, conanrun.sh, …)
  // into the output folder, which defaults to the cwd. tibs only needs the
  // populated cache, never those files — so run the install inside a throwaway
  // scratch directory instead of dirtying the user's source tree.
  //
  const auto scratch = std::filesystem::temp_directory_path() /
                       ("tibs_conan_install_" + std::to_string(::getpid()));

  std::error_code ec;
  std::filesystem::create_directories(scratch, ec);

  const auto result = Process::run_with_progress(
    {"conan", "install", "--requires=" + requirement, "--build=missing"}, scratch, "Installing",
    requirement + " (conan)");

  std::filesystem::remove_all(scratch, ec);

  return result.ok();
}

auto ConanSource::entries() -> std::vector<NativeCacheEntry>
{
  std::vector<NativeCacheEntry> entries;

  for (const auto& ref : refs_from_list(conan_output({"conan", "list", "*"})))
  {
    const auto package_id = first_package_id(conan_output({"conan", "list", ref + ":*"}));

    if (package_id.empty())
    {
      continue;
    }

    const auto folder = trim(conan_output({"conan", "cache", "path", ref + ":" + package_id}));

    std::error_code ec;

    if (folder.empty() || !std::filesystem::is_directory(folder, ec))
    {
      continue;
    }

    NativeCacheEntry entry;
    entry.name    = ref.substr(0, ref.find('/'));
    entry.version = ref.substr(ref.find('/') + 1);
    entry.path    = folder;
    entry.size    = CacheManager::directory_size(folder);

    entries.push_back(std::move(entry));
  }

  std::sort(entries.begin(), entries.end(), [](const auto& a, const auto& b)
            { return a.name != b.name ? a.name < b.name : a.version < b.version; });

  return entries;
}

auto ConanSource::remove(const std::string& ref) -> bool
{
  //
  // A bare name expands to every cached version of the package; a full
  // reference is passed through. `conan remove` deletes the recipe and all
  // its packages from the local cache.
  //
  std::vector<std::string> refs;

  if (ref.find('/') == std::string::npos)
  {
    for (const auto& entry : entries())
    {
      if (entry.name == ref)
      {
        refs.push_back(entry.name + "/" + entry.version);
      }
    }
  }
  else
  {
    refs.push_back(ref);
  }

  bool removed = true;

  for (const auto& target : refs)
  {
    //
    // -c confirms without the interactive yes/no prompt — conan asks for
    // confirmation even when stdin is not a TTY, which would hang forever on
    // our inherited stdin.
    //
    removed &= Process::run({"conan", "remove", "-c", target}, std::nullopt, /*dim=*/true).ok();
  }

  return removed;
}

auto ConanSource::detect_libraries(const std::filesystem::path& package_folder)
  -> std::vector<std::filesystem::path>
{
  //
  // The package folder is private to the package, so every library file in its
  // lib/ or lib64/ directory belongs to it — no stem filter.
  //
  return detail::scan_libraries(package_folder, {});
}

} // namespace Tibs::Package
