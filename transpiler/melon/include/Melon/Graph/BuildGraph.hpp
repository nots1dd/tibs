#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include <Melon/Graph/BuildTarget.hpp>
#include <Melon/Graph/ExternalDependency.hpp>
#include <Melon/Graph/GenerateRule.hpp>
#include <Melon/Graph/RawBlock.hpp>
#include <Melon/Graph/TestCase.hpp>

namespace Melon
{

//
// the post-configure build graph: fully evaluated, concrete, and flat.
// Options, variables, conditionals, and interpolation are gone by the time
// this structure exists — every backend consumes the same resolved graph.
//

struct BuildGraph
{
  std::string project_name;

  std::string project_version;

  std::vector<std::string> languages;

  //
  // absolute path of the root .melon file's directory.
  //

  std::filesystem::path root_dir;

  std::optional<std::int64_t> default_cpp_std;

  std::optional<std::int64_t> default_c_std;

  std::optional<std::int64_t> default_fortran_std;

  bool default_pic = false;

  std::vector<BuildTarget*> targets;

  std::vector<ExternalDependency*> dependencies;

  std::vector<GenerateRule*> generates;

  std::vector<TestCase> tests;

  std::vector<InstallRule> installs;

  std::vector<RawBlock> raw_blocks;

  //
  // transpile-time message output, printed by the CLI after the graph stage.
  //

  std::vector<std::string> messages;
};

} // namespace Melon
