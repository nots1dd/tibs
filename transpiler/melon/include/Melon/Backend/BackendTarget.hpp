#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include <Melon/AST/PropertyNode.hpp>
#include <Melon/AST/TargetNode.hpp>
#include <Melon/Graph/RawBlock.hpp>
#include <Melon/Lexer/SourceSpan.hpp>

namespace Melon
{

struct BackendTarget;

struct BackendSourceFile
{
  std::filesystem::path path;

  //
  // produced by a generate rule: the path is build-dir-relative and the file
  // does not exist at transpile time.
  //

  bool generated = false;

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

//
// reference to an entry in BackendGraph.dependencies by index.
//

struct BackendExternalDependency
{
  size_t index = 0;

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

  std::filesystem::path root_dir;

  std::vector<BackendSourceFile> sources;

  std::vector<BackendIncludeDirectory> include_dirs;

  std::vector<BackendDefine> defines;

  std::vector<BackendCompileOption> compile_options;

  std::vector<BackendLinkLibrary> link_options;

  std::vector<BackendLinkLibrary> link_libraries;

  std::vector<BackendDependency> dependencies;

  std::vector<BackendExternalDependency> external_dependencies;

  //
  // indices into BackendGraph.generates: the rules whose outputs feed this
  // target's sources.
  //

  std::vector<size_t> generate_edges;

  std::vector<std::string> aliases;

  std::optional<std::int64_t> cxx_standard;

  std::optional<std::int64_t> c_standard;

  std::optional<std::int64_t> fortran_standard;

  std::optional<bool> pic;

  std::optional<std::string> output_name;

  bool install = false;

  std::vector<RawBlock> native_blocks;
};

} // namespace Melon
