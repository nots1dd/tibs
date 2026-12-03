#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>

#include <Melon/CLI/FrontendPipeline.hpp>

namespace
{

//
// write a tiny two-file project into a temp directory: root melon.build with
// a library, and lib/melon.build with an executable depending on it.
//

struct SubdirProject
{
  std::filesystem::path root;

  SubdirProject()
  {
    root = std::filesystem::temp_directory_path() / "melon-subdir-test";

    std::filesystem::remove_all(root);
    std::filesystem::create_directories(root / "lib" / "src");
    std::filesystem::create_directories(root / "src");

    {
      std::ofstream file(root / "melon.build");

      file << R"(project "joined" {
  languages [cpp]

  static_library "core" {
    sources ["src/core.cpp"]
  }

  subdir "lib"
}
)";
    }

    {
      std::ofstream file(root / "src" / "core.cpp");
      file << "int core() { return 0; }\n";
    }

    {
      std::ofstream file(root / "lib" / "melon.build");

      file << R"(executable "tool" {
  sources ["src/tool.cpp"]
  deps [core]
}
)";
    }

    {
      std::ofstream file(root / "lib" / "src" / "tool.cpp");
      file << "int main() { return 0; }\n";
    }
  }

  ~SubdirProject() { std::filesystem::remove_all(root); }
};

} // namespace

TEST_CASE("subdir folds the child file into a flat graph with re-rooted paths")
{
  SubdirProject project;

  auto parsed = Melon::FrontendPipeline::parse((project.root / "melon.build").generic_string());

  UNSCOPED_INFO("parse success: " << parsed.success << " children: " << parsed.children.size());

  for (const auto& diagnostic : parsed.diagnostics)
  {
    UNSCOPED_INFO("parse diag: " << diagnostic.message);
  }

  auto result = Melon::FrontendPipeline::graph(std::move(parsed));

  for (const auto& diagnostic : result.semantic_diagnostics)
  {
    UNSCOPED_INFO("diag: " << diagnostic.message << " (code "
                           << static_cast<int>(diagnostic.code) << ")");
  }

  for (const auto& diagnostic : result.diagnostics)
  {
    UNSCOPED_INFO("parse diag: " << diagnostic.message);
  }

  for (const auto& child : result.children)
  {
    for (const auto& diagnostic : child->semantic_diagnostics)
    {
      UNSCOPED_INFO("child diag: " << diagnostic.message);
    }
  }

  REQUIRE(result.success);

  //
  // both targets land in one flat graph
  //

  REQUIRE(result.build_graph.targets.size() == 2);

  const auto* core = result.build_graph.targets[0];
  const auto* tool = result.build_graph.targets[1];

  REQUIRE(core->name.view() == "core");
  REQUIRE(tool->name.view() == "tool");

  //
  // the child's target depends on the parent's target
  //

  REQUIRE(tool->dependencies.size() == 1);
  REQUIRE(tool->dependencies[0].target == core);

  //
  // child paths re-root to the child directory
  //

  REQUIRE(tool->root_dir.filename() == "lib");
  REQUIRE(tool->sources[0].path.generic_string().find("lib/src/tool.cpp") != std::string::npos);
}

TEST_CASE("subdir of a missing directory is G010")
{
  SubdirProject project;

  {
    std::ofstream file(project.root / "melon.build");

    file << R"(project "broken" {
  subdir "does-not-exist"
}
)";
  }

  auto result =
    Melon::FrontendPipeline::parse((project.root / "melon.build").generic_string());

  REQUIRE_FALSE(result.success);

  bool found = false;

  for (const auto& diagnostic : result.diagnostics)
  {
    if (diagnostic.code == Melon::DiagnosticCode::SubdirNotFound)
    {
      found = true;
      break;
    }
  }

  REQUIRE(found);
}
