#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include <Melon/AST/PropertyNode.hpp>
#include <Melon/AST/TargetNode.hpp>
#include <Melon/Graph/BuildDirective.hpp>
#include <Melon/Lexer/SourceSpan.hpp>

namespace Melon
{

struct BackendTarget;

struct BackendSourceFile
{
  std::filesystem::path path;

  SourceSpan span;
};

struct BackendIncludeDirectory
{
  std::filesystem::path path;

  SourceSpan span;

  Visibility visibility = Visibility::Default;
};

struct BackendDefine
{
  std::string value;

  SourceSpan span;

  Visibility visibility = Visibility::Default;
};

struct BackendCompileOption
{
  std::string value;

  SourceSpan span;

  Visibility visibility = Visibility::Default;
};

struct BackendLinkLibrary
{
  std::string value;

  SourceSpan span;

  Visibility visibility = Visibility::Default;
};

struct BackendDependency
{
  BackendTarget* target = nullptr;

  Visibility visibility = Visibility::Private;

  SourceSpan span;
};

struct BackendTarget
{
  size_t id = 0;

  TargetType type = TargetType::Executable;

  std::string name;

  SourceSpan span;

  std::filesystem::path output;

  std::vector<BackendSourceFile> sources;

  std::vector<BackendIncludeDirectory> include_dirs;

  std::vector<BackendDefine> defines;

  std::vector<BackendCompileOption> compile_options;

  std::vector<BackendLinkLibrary> link_libraries;

  std::vector<BackendDependency> dependencies;

  std::vector<std::string> aliases;

  std::optional<std::int64_t> cxx_standard;

  std::optional<std::int64_t> c_standard;

  std::optional<std::int64_t> fortran_standard;

  std::vector<std::string> native_blocks;

  std::vector<BuildDirective> directives;
};

} // namespace Melon
