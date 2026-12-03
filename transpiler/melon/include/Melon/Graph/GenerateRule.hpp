#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include <Melon/Lexer/SourceSpan.hpp>

namespace Melon
{

//
// a `generate` command edge: concrete inputs, build-dir-relative outputs,
// and a fully-interpolated command string.
//

struct GenerateRule
{
  std::string name;

  std::vector<std::string> inputs;

  std::vector<std::string> outputs;

  std::string command;

  std::filesystem::path root_dir;

  SourceSpan span;
};

} // namespace Melon
