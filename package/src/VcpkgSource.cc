#include <Tibs/Package/VcpkgSource.hpp>

#include <algorithm>
#include <cstdlib>

#include <Tibs/Package/CacheManager.hpp>
#include <Tibs/Package/LibraryScan.hpp>
#include <Tibs/Package/Strings.hpp>
#include <Tibs/Process.hpp>

namespace Tibs::Package
{

namespace
{

namespace fs = std::filesystem;

//
// Locate the vcpkg installation root: $VCPKG_ROOT when it points at a tree
// with an installed/ directory, otherwise the parent of the vcpkg executable
// on PATH. Returns nullopt when no usable installation is found.
//
auto vcpkg_root() -> std::optional<fs::path>
{
  std::error_code ec;

  if (const char* root = std::getenv("VCPKG_ROOT"); root != nullptr && root[0] != '\0')
  {
    if (fs::is_directory(fs::path(root) / "installed", ec))
    {
      return fs::path(root);
    }
  }

  const auto which = Process::capture({"which", "vcpkg"});

  if (!which.ok())
  {
    return std::nullopt;
  }

  auto root = fs::path(trim(which.output));

  if (root.filename() == "vcpkg")
  {
    root = root.parent_path();
  }

  if (fs::is_directory(root / "installed", ec))
  {
    return root;
  }

  return std::nullopt;
}

//
// Whether a triplet directory contains the given port: vcpkg installs a
// share/<name>/copyright marker for every port it builds.
//
auto contains_port(const fs::path& triplet, const std::string& name) -> bool
{
  std::error_code ec;

  return fs::exists(triplet / "share" / name / "copyright", ec);
}

} // namespace

auto VcpkgSource::find(const std::string& name) -> std::optional<std::filesystem::path>
{
  const auto root = vcpkg_root();

  if (!root.has_value())
  {
    return std::nullopt;
  }

  const auto installed = *root / "installed";

  std::error_code ec;

  //
  // Honour an explicit triplet override first, then scan the installed trees
  // for one that contains the port.
  //
  if (const char* triplet = std::getenv("VCPKG_DEFAULT_TRIPLET");
      triplet != nullptr && triplet[0] != '\0')
  {
    const auto dir = installed / triplet;

    if (contains_port(dir, name))
    {
      return dir;
    }
  }

  for (const auto& entry : fs::directory_iterator(installed, ec))
  {
    if (!entry.is_directory() || entry.path().filename() == "vcpkg")
    {
      continue;
    }

    if (contains_port(entry.path(), name))
    {
      return entry.path();
    }
  }

  return std::nullopt;
}

auto VcpkgSource::available() -> bool
{
  return vcpkg_root().has_value();
}

auto VcpkgSource::install(const std::string& name) -> bool
{
  return Process::run_with_progress({"vcpkg", "install", name}, std::nullopt, "Installing",
                                    name + " (vcpkg)")
    .ok();
}

auto VcpkgSource::remove(const std::string& name) -> bool
{
  return Process::run({"vcpkg", "remove", name}, std::nullopt, /*dim=*/true).ok();
}

auto VcpkgSource::detect_libraries(const std::filesystem::path& triplet_root,
                                   const std::string& name) -> std::vector<std::filesystem::path>
{
  //
  // Name stems the port's libraries can match: the name itself and lib-trimmed
  // variants (zlib's library is libz). vcpkg ports carry no name→library
  // metadata, so this is the best available heuristic for the shared triplet
  // lib/ directory.
  //
  std::vector<std::string> stems{name};

  if (name.size() > 3 && name.compare(name.size() - 3, 3, "lib") == 0)
  {
    stems.push_back(name.substr(0, name.size() - 3)); // zlib -> z
  }

  if (name.compare(0, 3, "lib") == 0)
  {
    stems.push_back(name.substr(3));
  }

  return detail::scan_libraries(triplet_root, stems);
}

auto VcpkgSource::entries() -> std::vector<NativeCacheEntry>
{
  std::vector<NativeCacheEntry> entries;

  const auto root = vcpkg_root();

  if (!root.has_value())
  {
    return entries;
  }

  const auto installed = *root / "installed";

  std::error_code ec;

  if (!fs::is_directory(installed, ec))
  {
    return entries;
  }

  for (const auto& triplet : fs::directory_iterator(installed, ec))
  {
    if (!triplet.is_directory() || triplet.path().filename() == "vcpkg")
    {
      continue;
    }

    const auto share = triplet.path() / "share";

    if (!fs::is_directory(share, ec))
    {
      continue;
    }

    for (const auto& port : fs::directory_iterator(share, ec))
    {
      if (!port.is_directory() || !fs::exists(port.path() / "copyright", ec))
      {
        continue;
      }

      NativeCacheEntry entry;
      entry.name = port.path().filename().string();
      entry.path = triplet.path();
      entry.size = CacheManager::directory_size(port.path());

      for (const auto& library : detect_libraries(triplet.path(), entry.name))
      {
        entry.size += fs::file_size(library, ec);
      }

      entries.push_back(std::move(entry));
    }
  }

  std::sort(entries.begin(), entries.end(), [](const auto& a, const auto& b)
            { return a.name != b.name ? a.name < b.name : a.path < b.path; });

  return entries;
}

} // namespace Tibs::Package
