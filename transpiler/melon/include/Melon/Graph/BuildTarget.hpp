#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include <Melon/AST/TargetType.hpp>
#include <Melon/Graph/CompileOption.hpp>
#include <Melon/Graph/Define.hpp>
#include <Melon/Graph/IncludeDirectory.hpp>
#include <Melon/Graph/LinkLibrary.hpp>
#include <Melon/Graph/RawBlock.hpp>
#include <Melon/Graph/SourceFile.hpp>
#include <Melon/Support/InternedString.hpp>

namespace Melon
{

struct BuildTarget;
struct ExternalDependency;
struct GenerateRule;

//
// a dependency on another Melon target.
//

struct Dependency
{
  BuildTarget* target = nullptr;

  Visibility visibility = Visibility::Private;

  SourceSpan span;
};

//
// a dependency on a declared external dependency (system or fetched).
//

struct ExternalDependencyRef
{
  const ExternalDependency* dependency = nullptr;

  Visibility visibility = Visibility::Private;

  SourceSpan span;
};

struct BuildTarget
{
  TargetType type = TargetType::Executable;

  size_t id = 0;

  InternedString name;

  std::string backend_name;

  SourceSpan span;

  //
  // directory of the .melon file that declared this target. All relative
  // paths on the target re-root here (subdir support).
  //

  std::filesystem::path root_dir;

  std::vector<SourceFile> sources;

  std::vector<IncludeDirectory> include_dirs;

  std::vector<Define> defines;

  std::vector<CompileOption> compile_options;

  std::vector<LinkLibrary> link_options;

  //
  // raw system-library strings from `deps` entries.
  //

  std::vector<LinkLibrary> link_libraries;

  std::vector<Dependency> dependencies;

  std::vector<ExternalDependencyRef> external_dependencies;

  //
  // generate blocks whose outputs feed this target's sources; backends use
  // the edges to order custom commands before compilation.
  //

  std::vector<const GenerateRule*> generate_edges;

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
