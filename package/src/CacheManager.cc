#include <Tibs/Package/CacheManager.hpp>

#include <algorithm>
#include <array>
#include <ctime>
#include <fstream>
#include <sstream>
#include <unordered_map>

#include <toml++/toml.hpp>

#include <Tibs/Error.hpp>
#include <Tibs/Package/Cache.hpp>
#include <Tibs/Package/TomlString.hpp>

namespace Tibs::Package
{

namespace
{

namespace fs = std::filesystem;

auto now_epoch() -> std::int64_t { return static_cast<std::int64_t>(std::time(nullptr)); }

auto has_cmakelists(const fs::path& path) -> bool
{
  std::error_code ec;
  return fs::exists(path / "CMakeLists.txt", ec);
}

//
// The index is a flat list of [[package]] tables. We keep it minimal and parse
// it back into CacheEntry records (without sizes — those are computed lazily).
//
auto load_index() -> std::vector<CacheEntry>
{
  const auto path = Cache::index_path();

  std::error_code ec;
  if (!fs::exists(path, ec))
  {
    return {};
  }

  toml::table root;
  try
  {
    root = toml::parse_file(path.string());
  }
  catch (const toml::parse_error&)
  {
    return {}; // a corrupt index is treated as empty; it will be rebuilt
  }

  std::vector<CacheEntry> entries;

  const auto* packages = root.get_as<toml::array>("package");
  if (packages == nullptr)
  {
    return {};
  }

  for (const auto& node : *packages)
  {
    const auto* table = node.as_table();
    if (table == nullptr)
    {
      continue;
    }

    CacheEntry entry;
    entry.name      = (*table)["name"].value_or(std::string{});
    entry.url       = (*table)["url"].value_or(std::string{});
    entry.ref       = (*table)["ref"].value_or(std::string{});
    entry.commit    = (*table)["commit"].value_or(std::string{});
    entry.path      = fs::path((*table)["path"].value_or(std::string{}));
    entry.last_used = (*table)["last_used"].value_or<std::int64_t>(0);

    if (const auto* consumers = (*table)["consumers"].as_array())
    {
      for (const auto& consumer : *consumers)
      {
        if (const auto* str = consumer.as_string())
        {
          entry.consumers.push_back(str->get());
        }
      }
    }

    entries.push_back(std::move(entry));
  }

  return entries;
}

auto save_index(const std::vector<CacheEntry>& entries) -> void
{
  const auto path = Cache::index_path();

  std::error_code ec;
  fs::create_directories(path.parent_path(), ec);

  // Sorted by name then commit so the index has a stable on-disk diff.
  std::vector<CacheEntry> sorted = entries;
  std::sort(sorted.begin(), sorted.end(),
            [](const auto& a, const auto& b)
            { return a.name != b.name ? a.name < b.name : a.commit < b.commit; });

  std::ostringstream out;
  out << "# tibs cache index — auto-generated. Tracks provenance + usage for\n";
  out << "# the content-addressed checkouts under cache/git/.\n";

  const auto field = [&](const char* key, const std::string& value)
  {
    if (!value.empty())
    {
      out << key << " = \"" << toml_escape(value) << "\"\n";
    }
  };

  for (const auto& entry : sorted)
  {
    out << "\n[[package]]\n";
    field("name", entry.name);
    field("url", entry.url);
    field("ref", entry.ref);
    field("commit", entry.commit);
    field("path", entry.path.generic_string());
    out << "last_used = " << entry.last_used << "\n";

    out << "consumers = [";
    for (std::size_t i = 0; i < entry.consumers.size(); ++i)
    {
      out << (i == 0 ? "" : ", ") << "\"" << toml_escape(entry.consumers[i]) << "\"";
    }
    out << "]\n";
  }

  std::ofstream stream(path);
  if (!stream)
  {
    throw TibsError("failed to write cache index '" + path.string() + "'");
  }

  stream << out.str();
}

//
// Slug of a checkout's parent directory — the human-readable repo identifier the
// cache lays out under cache/git/<slug>/<commit>. Used to name orphan entries.
//
auto slug_of(const fs::path& checkout) -> std::string
{
  return checkout.parent_path().filename().string();
}

//
// Walk cache/git/<slug>/<commit> and return every checkout directory present on
// disk. Lets us surface entries the index never recorded (e.g. pre-index
// caches, or a hand-deleted index).
//
auto scan_disk() -> std::vector<fs::path>
{
  std::vector<fs::path> checkouts;

  const auto root = Cache::git_root();

  std::error_code ec;
  if (!fs::is_directory(root, ec))
  {
    return checkouts;
  }

  for (const auto& repo : fs::directory_iterator(root, ec))
  {
    if (!repo.is_directory())
    {
      continue;
    }

    for (const auto& commit : fs::directory_iterator(repo.path(), ec))
    {
      if (commit.is_directory())
      {
        checkouts.push_back(commit.path());
      }
    }
  }

  return checkouts;
}

} // namespace

//
// Recursive on-disk byte count for a checkout. Tolerant of races/permission
// errors — a dependency directory under our control rarely hits these, and a
// best-effort size is better than throwing from an inventory command.
//
auto CacheManager::directory_size(const fs::path& path) -> std::uintmax_t
{
  std::error_code ec;

  if (!fs::exists(path, ec))
  {
    return 0;
  }

  if (fs::is_regular_file(path, ec))
  {
    return fs::file_size(path, ec);
  }

  std::uintmax_t total = 0;

  for (auto it = fs::recursive_directory_iterator(path, fs::directory_options::skip_permission_denied,
                                                  ec);
       !ec && it != fs::recursive_directory_iterator(); it.increment(ec))
  {
    std::error_code fec;
    if (it->is_regular_file(fec))
    {
      total += it->file_size(fec);
    }
  }

  return total;
}

auto CacheManager::entries() -> std::vector<CacheEntry>
{
  auto indexed = load_index();

  // Index entries keyed by path for reconciliation against disk.
  std::unordered_map<std::string, std::size_t> by_path;
  for (std::size_t i = 0; i < indexed.size(); ++i)
  {
    by_path.emplace(indexed[i].path.generic_string(), i);
  }

  // Fold in any on-disk checkouts the index does not know about.
  for (const auto& checkout : scan_disk())
  {
    if (by_path.contains(checkout.generic_string()))
    {
      continue;
    }

    CacheEntry orphan;
    orphan.name   = slug_of(checkout);
    orphan.commit = checkout.filename().string();
    orphan.path   = checkout;

    indexed.push_back(std::move(orphan));
  }

  // Hydrate live disk facts.
  for (auto& entry : indexed)
  {
    std::error_code ec;
    entry.on_disk          = fs::exists(entry.path, ec);
    entry.is_cmake_project = entry.on_disk && has_cmakelists(entry.path);
    entry.size             = entry.on_disk ? directory_size(entry.path) : 0;

    if (entry.name.empty())
    {
      entry.name = slug_of(entry.path);
    }
  }

  std::sort(indexed.begin(), indexed.end(),
            [](const auto& a, const auto& b)
            { return a.name != b.name ? a.name < b.name : a.commit < b.commit; });

  return indexed;
}

auto CacheManager::total_size() -> std::uintmax_t
{
  //
  // Sizes come straight from the disk scan: unlike entries(), no index parsing
  // or hydration is needed just to know how much space the cache occupies
  // (e.g. for `tibs cache clean`).
  //
  std::uintmax_t total = 0;

  for (const auto& checkout : scan_disk())
  {
    total += directory_size(checkout);
  }

  return total;
}

auto CacheManager::record(const std::string& name, const std::string& url, const std::string& ref,
                          const std::string& commit, const std::filesystem::path& path,
                          const std::string& consumer) -> void
{
  auto index = load_index();

  const auto key = path.generic_string();

  auto it = std::find_if(index.begin(), index.end(),
                         [&](const auto& entry) { return entry.path.generic_string() == key; });

  CacheEntry* entry = nullptr;

  if (it == index.end())
  {
    index.push_back(CacheEntry{});
    entry = &index.back();
  }
  else
  {
    entry = &*it;
  }

  entry->name      = name;
  entry->url       = url;
  entry->ref       = ref;
  entry->commit    = commit;
  entry->path      = path;
  entry->last_used = now_epoch();

  if (!consumer.empty() &&
      std::find(entry->consumers.begin(), entry->consumers.end(), consumer) ==
        entry->consumers.end())
  {
    entry->consumers.push_back(consumer);
  }

  save_index(index);
}

auto CacheManager::find_by_name(const std::string& name) -> std::optional<CacheEntry>
{
  //
  // Several commits of the same package can coexist in the cache (different
  // projects pin different versions), so pick deterministically: the most
  // recently used on-disk, CMake-buildable match.
  //
  std::optional<CacheEntry> best;

  for (auto& entry : load_index())
  {
    if (entry.name != name)
    {
      continue;
    }

    std::error_code ec;
    if (!fs::exists(entry.path, ec) || !has_cmakelists(entry.path))
    {
      continue;
    }

    if (!best.has_value() || entry.last_used > best->last_used)
    {
      entry.on_disk          = true;
      entry.is_cmake_project = true;

      best = entry;
    }
  }

  return best;
}

auto CacheManager::find(const std::string& query) -> std::optional<CacheEntry>
{
  const auto all = entries();

  const auto matches = [&](const CacheEntry& entry)
  {
    return entry.name == query || slug_of(entry.path) == query ||
           (!entry.commit.empty() && entry.commit.rfind(query, 0) == 0);
  };

  const auto hit = std::find_if(all.begin(), all.end(), matches);

  return hit == all.end() ? std::nullopt : std::optional<CacheEntry>(*hit);
}

auto CacheManager::remove(const std::string& query) -> std::optional<CacheRemoval>
{
  const auto found = find(query);

  if (!found.has_value())
  {
    return std::nullopt;
  }

  const auto hit = *found;

  CacheRemoval removal{.name = hit.name, .freed = hit.size};

  std::error_code ec;
  fs::remove_all(hit.path, ec);

  // Drop the now-empty repo (slug) directory if this was its last checkout.
  if (const auto parent = hit.path.parent_path(); fs::is_directory(parent, ec) &&
                                                   fs::is_empty(parent, ec))
  {
    fs::remove(parent, ec);
  }

  // Rewrite the index without the removed entry.
  auto index = load_index();
  const auto key = hit.path.generic_string();
  std::erase_if(index, [&](const auto& entry) { return entry.path.generic_string() == key; });
  save_index(index);

  return removal;
}

auto CacheManager::clean() -> std::uintmax_t
{
  const auto freed = total_size();

  std::error_code ec;
  fs::remove_all(Cache::git_root(), ec);
  fs::remove(Cache::index_path(), ec);

  return freed;
}

auto CacheManager::human_size(std::uintmax_t bytes) -> std::string
{
  constexpr std::array<const char*, 5> units{"B", "KiB", "MiB", "GiB", "TiB"};

  auto        value = static_cast<double>(bytes);
  std::size_t unit  = 0;

  while (value >= 1024.0 && unit + 1 < units.size())
  {
    value /= 1024.0;
    ++unit;
  }

  std::ostringstream out;
  out.setf(std::ios::fixed);
  out.precision(unit == 0 ? 0 : 1);
  out << value << ' ' << units[unit];

  return out.str();
}

} // namespace Tibs::Package
