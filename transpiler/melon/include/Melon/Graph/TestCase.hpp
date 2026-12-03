#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <Melon/Lexer/SourceSpan.hpp>

namespace Melon
{

struct BuildTarget;

struct TestCase
{
  std::string name;

  BuildTarget* run = nullptr;

  std::vector<std::string> args;

  std::optional<std::int64_t> timeout;

  SourceSpan span;
};

enum class InstallKind
{
  Headers,
  Data,
};

struct InstallRule
{
  InstallKind kind = InstallKind::Data;

  std::vector<std::string> files;

  //
  // destination for Data installs; Headers always go to the include root.
  //

  std::string dir;

  std::filesystem::path root_dir;

  SourceSpan span;
};

} // namespace Melon
