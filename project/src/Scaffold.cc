#include <Tibs/Project/Scaffold.hpp>

#include <fstream>
#include <string_view>

#include <Melon/Diagnostics/ANSI.hpp>

#include <Tibs/Console.hpp>
#include <Tibs/Error.hpp>
#include <Tibs/Process.hpp>
#include <Tibs/Project/Manifest.hpp>

namespace Tibs::Project
{

namespace
{

auto write_file(const std::filesystem::path& path, const std::string& contents) -> void
{
  std::filesystem::create_directories(path.parent_path());

  std::ofstream stream(path);

  if (!stream)
  {
    throw TibsError("failed to create '" + path.string() + "'");
  }

  stream << contents;
}

//
// Write only when the file does not exist, so `tibs init` is safe to run inside
// an existing project: the user's own sources (and .gitignore) are never
// clobbered by the scaffold. Returns false (and reports) when the file was
// already there.
//
auto write_file_if_absent(const std::filesystem::path& path, const std::string& contents,
                          std::string_view label) -> bool
{
  if (std::filesystem::exists(path))
  {
    Console::status("Kept", std::string(label) + " (already exists)", Melon::ANSI::Cyan);

    return false;
  }

  write_file(path, contents);

  return true;
}

//
// Initial build.melon describing a single executable, in the current melon
// syntax. Kept intentionally minimal — the user owns this file and grows it.
// The project name doubles as the default executable target name.
//
auto default_build_melon(const std::string& name, int cpp_standard) -> std::string
{
  return "project \"" + name +
         "\" {\n"
         "  cpp_std " +
         std::to_string(cpp_standard) +
         "\n\n"
         "  executable \"" +
         name +
         "\" {\n"
         "    sources [\n"
         "      \"src/main.cpp\"\n"
         "    ]\n"
         "  }\n"
         "}\n";
}

auto default_main_cpp(const std::string& name) -> std::string
{
  return "#include <iostream>\n\n"
         "auto main() -> int\n"
         "{\n"
         "  std::cout << \"Hello from " +
         name +
         "!\\n\";\n"
         "  return 0;\n"
         "}\n";
}

} // namespace

auto Scaffold::materialise(const Workspace& workspace, const std::string& name) -> void
{
  if (std::filesystem::exists(workspace.manifest_path))
  {
    throw TibsError("a tibs project already exists at '" + workspace.root.string() + "'");
  }

  auto manifest = Manifest::scaffold(name);
  manifest.save(workspace.manifest_path);

  write_file_if_absent(workspace.root / manifest.project.build_file,
                       default_build_melon(name, manifest.project.cpp_standard),
                       manifest.project.build_file);

  write_file_if_absent(workspace.root / "src" / "main.cpp", default_main_cpp(name),
                       "src/main.cpp");

  write_file_if_absent(workspace.root / ".gitignore", "/build/\n/tibs.lock.bak\n", ".gitignore");

  Console::status("Created", "tibs project '" + name + "' at " + workspace.root.string());

  //
  // Best-effort git init. A failure (git missing, already a repo) is not fatal.
  //
  if (!std::filesystem::exists(workspace.root / ".git"))
  {
    const auto init = Process::run({"git", "init", "--quiet"}, workspace.root);

    if (init.ok())
    {
      Console::status("Initialized", "git repository");
    }
  }
}

auto Scaffold::create_new(const std::string& name, const std::filesystem::path& parent) -> Workspace
{
  if (name.empty())
  {
    throw TibsError("project name must not be empty");
  }

  const auto root = std::filesystem::absolute(parent) / name;

  if (std::filesystem::exists(root) && !std::filesystem::is_empty(root))
  {
    throw TibsError("destination '" + root.string() + "' already exists and is not empty");
  }

  std::filesystem::create_directories(root);

  const auto workspace = Workspace::at(root);
  materialise(workspace, name);

  return workspace;
}

auto Scaffold::init_here(const std::filesystem::path& dir) -> Workspace
{
  const auto root = std::filesystem::absolute(dir);
  const auto name = root.filename().string();

  const auto workspace = Workspace::at(root);
  materialise(workspace, name);

  return workspace;
}

} // namespace Tibs::Project
