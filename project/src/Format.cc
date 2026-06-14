#include <Tibs/Project/Format.hpp>

#include <vector>

#include <Tibs/Console.hpp>
#include <Tibs/Error.hpp>
#include <Tibs/Process.hpp>

namespace Tibs::Project
{

namespace
{

auto is_source(const std::filesystem::path& path) -> bool
{
  static const std::vector<std::string> extensions{".c",   ".cc",  ".cpp", ".cxx",
                                                    ".h",   ".hh",  ".hpp", ".hxx"};

  const auto extension = path.extension().string();

  for (const auto& candidate : extensions)
  {
    if (extension == candidate)
    {
      return true;
    }
  }

  return false;
}

//
// Collect C/C++ sources under the project's src/ and include/ trees.
//
auto collect_sources(const Workspace& workspace) -> std::vector<std::string>
{
  std::vector<std::string> files;

  for (const char* subdir : {"src", "include"})
  {
    const auto base = workspace.root / subdir;

    std::error_code ec;
    if (!std::filesystem::exists(base, ec))
    {
      continue;
    }

    for (const auto& entry : std::filesystem::recursive_directory_iterator(base, ec))
    {
      if (entry.is_regular_file() && is_source(entry.path()))
      {
        files.push_back(entry.path().string());
      }
    }
  }

  return files;
}

} // namespace

auto Format::format(const Workspace& workspace) -> int
{
  const auto sources = collect_sources(workspace);

  if (sources.empty())
  {
    Console::warn("no sources found to format");

    return 0;
  }

  std::vector<std::string> argv{"clang-format", "-i"};
  argv.insert(argv.end(), sources.begin(), sources.end());

  Console::status("Formatting", std::to_string(sources.size()) + " file(s)");

  return Process::run(argv, workspace.root).exit_code;
}

auto Format::lint(const Workspace& workspace) -> int
{
  const auto sources = collect_sources(workspace);

  if (sources.empty())
  {
    Console::warn("no sources found to lint");

    return 0;
  }

  std::vector<std::string> argv{"clang-tidy"};

  std::error_code ec;
  if (std::filesystem::exists(workspace.build_dir / "compile_commands.json", ec))
  {
    argv.push_back("-p");
    argv.push_back(workspace.build_dir.string());
  }

  argv.insert(argv.end(), sources.begin(), sources.end());

  Console::status("Linting", std::to_string(sources.size()) + " file(s)");

  return Process::run(argv, workspace.root).exit_code;
}

} // namespace Tibs::Project
