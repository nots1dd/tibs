#include <Tibs/Package/Vendor.hpp>

#include <Tibs/Console.hpp>
#include <Tibs/Error.hpp>

namespace Tibs::Package
{

namespace
{

auto is_source_dep(const ResolvedDependency& dep) -> bool
{
  return (dep.kind == SourceKind::Git || dep.kind == SourceKind::Path) &&
         !dep.source_path.empty();
}

auto vendored_path(const std::filesystem::path& root, const ResolvedDependency& dep)
  -> std::filesystem::path
{
  return root / Vendor::kDir / dep.name;
}

} // namespace

auto Vendor::materialize(const std::filesystem::path& root,
                         const std::vector<ResolvedDependency>& resolved) -> std::size_t
{
  std::size_t count = 0;

  for (const auto& dep : resolved)
  {
    if (!is_source_dep(dep))
    {
      continue;
    }

    const auto destination = vendored_path(root, dep);

    std::error_code ec;
    std::filesystem::remove_all(destination, ec);
    std::filesystem::create_directories(destination.parent_path(), ec);

    std::filesystem::copy(dep.source_path, destination,
                          std::filesystem::copy_options::recursive |
                            std::filesystem::copy_options::overwrite_existing,
                          ec);

    if (ec)
    {
      throw TibsError("failed to vendor '" + dep.name + "' into '" + destination.string() +
                      "': " + ec.message());
    }

    // Drop VCS metadata so the vendored tree is a plain source snapshot.
    std::filesystem::remove_all(destination / ".git", ec);

    Console::status("Vendored", dep.name + " → " + (std::string(kDir) + "/" + dep.name));

    ++count;
  }

  return count;
}

} // namespace Tibs::Package
