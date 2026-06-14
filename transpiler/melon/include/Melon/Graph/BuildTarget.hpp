#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <Melon/AST/TargetType.hpp>
#include <Melon/Graph/BuildDirective.hpp>
#include <Melon/Graph/CompileOption.hpp>
#include <Melon/Graph/Define.hpp>
#include <Melon/Graph/IncludeDirectory.hpp>
#include <Melon/Graph/LinkLibrary.hpp>
#include <Melon/Graph/SourceFile.hpp>
#include <Melon/Support/InternedString.hpp>

namespace Melon
{

struct Dependency;

struct BuildTarget
{
  TargetType type = TargetType::Executable;

  size_t id = 0;

  InternedString name;

  std::string backend_name;

  SourceSpan span;

  std::vector<SourceFile> sources;

  std::vector<IncludeDirectory> include_dirs;

  std::vector<Define> defines;

  std::vector<CompileOption> compile_options;

  std::vector<LinkLibrary> link_libraries;

  std::vector<Dependency> dependencies;

  //
  // alternate names emitted as add_library(<alias> ALIAS <real>) after the
  // primary target. Empty for executables. CMake forbids ALIAS on executables.
  //
  std::vector<std::string> aliases;

  //
  // language-standard knobs. Project-scope `cpp_standard` lowers to a top-
  // level `set(CMAKE_CXX_STANDARD N)`, not to a target field; these store
  // the per-target form only.
  //
  std::optional<std::int64_t> cxx_standard;

  std::optional<std::int64_t> c_standard;

  std::optional<std::int64_t> fortran_standard;

  std::vector<std::string> native_blocks;

  std::vector<BuildDirective> directives;
};

struct Dependency
{
  BuildTarget* target = nullptr;

  Visibility visibility = Visibility::Private;

  SourceSpan span;
};

} // namespace Melon
