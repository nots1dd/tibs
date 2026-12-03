#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include <Melon/Backend/BackendTarget.hpp>
#include <Melon/Graph/ExternalDependency.hpp>
#include <Melon/Graph/GenerateRule.hpp>
#include <Melon/Graph/RawBlock.hpp>
#include <Melon/Graph/TestCase.hpp>

namespace Melon
{

struct BackendTestCase
{
  std::string name;

  BackendTarget* run = nullptr;

  std::vector<std::string> args;

  std::optional<std::int64_t> timeout;

  SourceSpan span;
};

//
// the backend-facing graph: fully resolved, flat, and concrete. Paths are
// absolute (source-rooted) except generated sources and generate outputs,
// which are build-dir-relative.
//

struct BackendGraph
{
  std::string project_name;

  std::string project_version;

  std::vector<std::string> languages;

  //
  // absolute path of the root .melon file's directory; backends render paths
  // relative to it for portable output.
  //

  std::filesystem::path root_dir;

  std::vector<BackendTarget*> targets;

  std::vector<ExternalDependency> dependencies;

  std::vector<GenerateRule> generates;

  std::vector<BackendTestCase> tests;

  std::vector<InstallRule> installs;

  std::vector<RawBlock> raw_blocks;
};

} // namespace Melon
