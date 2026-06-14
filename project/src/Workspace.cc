#include <Tibs/Project/Workspace.hpp>

#include <Tibs/Error.hpp>

namespace Tibs::Project
{

auto Workspace::at(const std::filesystem::path& root) -> Workspace
{
  const auto absolute = std::filesystem::absolute(root);

  return Workspace{
    .root          = absolute,
    .manifest_path = absolute / kManifestName,
    .lockfile_path = absolute / kLockfileName,
    .build_dir     = absolute / kBuildDirName,
  };
}

auto Workspace::discover(const std::filesystem::path& start) -> Workspace
{
  auto current = std::filesystem::absolute(start);

  while (true)
  {
    if (std::filesystem::exists(current / kManifestName))
    {
      return at(current);
    }

    if (!current.has_parent_path() || current.parent_path() == current)
    {
      break;
    }

    current = current.parent_path();
  }

  throw TibsError(std::string("could not find ") + kManifestName +
                  " in the current directory or any parent (run `tibs new` or `tibs init`)");
}

} // namespace Tibs::Project
