#include <Tibs/Project/Lifecycle.hpp>

#include <Tibs/Console.hpp>

namespace Tibs::Project
{

namespace
{

auto remove_if_present(const std::filesystem::path& path, std::string_view label) -> void
{
  std::error_code ec;

  if (!std::filesystem::exists(path, ec))
  {
    return;
  }

  std::filesystem::remove_all(path, ec);

  if (!ec)
  {
    Console::status("Removed", std::string(label));
  }
}

} // namespace

auto Lifecycle::clean(const Workspace& workspace) -> void
{
  remove_if_present(workspace.build_dir, "build/");
}

auto Lifecycle::destroy(const Workspace& workspace) -> void
{
  remove_if_present(workspace.build_dir, "build/");
  remove_if_present(workspace.root / "CMakeLists.txt", "CMakeLists.txt");
  remove_if_present(workspace.lockfile_path, "tibs.lock");
  remove_if_present(workspace.root / "_tibs", "_tibs/");
  remove_if_present(workspace.root / "deps", "deps/");
}

} // namespace Tibs::Project
