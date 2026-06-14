#pragma once

#include <filesystem>
#include <string>

#include <Tibs/Project/Workspace.hpp>

namespace Tibs::Project
{

//
// Project creation — the "birth" end of the lifecycle. Lays down tibs.toml, an
// initial build.melon, a src/main.cpp, a .gitignore and (best-effort) a git
// repository. Refuses to clobber an existing manifest.
//
class Scaffold
{
public:
  //
  // Create directory `name` under `parent` (default: cwd) and populate it.
  //
  static auto create_new(const std::string& name,
                         const std::filesystem::path& parent = std::filesystem::current_path())
    -> Workspace;

  //
  // Initialise the current directory as a tibs project. Project name defaults
  // to the directory's name.
  //
  static auto init_here(const std::filesystem::path& dir = std::filesystem::current_path())
    -> Workspace;

private:
  static auto materialise(const Workspace& workspace, const std::string& name) -> void;
};

} // namespace Tibs::Project
