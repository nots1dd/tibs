#include <Tibs/Package/Vendor.hpp>

#include <Melon/Diagnostics/ANSI.hpp>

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

    //
    // The resolver prefers an already-vendored copy (deps/<name>) over the
    // cache, so a second `tibs vendor` resolves dep.source_path to the
    // destination itself. Deleting the destination before copying would erase
    // the vendored tree — the one copy of the sources the offline build has —
    // so detect the self-copy and keep the snapshot as-is.
    //
    std::error_code ec;

    if (std::filesystem::equivalent(dep.source_path, destination, ec))
    {
      Console::status("Keeping", dep.name + " (already vendored)", Melon::ANSI::Cyan);
      continue;
    }

    std::filesystem::remove_all(destination, ec);
    std::filesystem::create_directories(destination.parent_path(), ec);

    // Destination was just removed above, so a plain recursive copy suffices.
    std::filesystem::copy(dep.source_path, destination, std::filesystem::copy_options::recursive,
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
