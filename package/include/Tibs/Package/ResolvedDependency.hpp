#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include <Tibs/Package/DependencySource.hpp>

namespace Tibs::Package
{

//
// A dependency after resolution: a concrete location (for source deps) and the
// exact pin recorded in the lockfile. The resolver emits these in dependency
// order (transitive deps before the targets that consume them) so the CMake
// prelude can add_subdirectory them safely.
//
struct ResolvedDependency
{
  std::string name;
  SourceKind  kind = SourceKind::Git;

  //
  // On-disk location for source deps (git cache checkout or canonical local
  // path). Empty for system/conan/vcpkg.
  //
  std::filesystem::path source_path;

  //
  // Whether source_path contains a CMakeLists.txt (→ add_subdirectory) versus
  // just headers (→ synthesised INTERFACE target).
  //
  bool is_cmake_project = false;

  //
  // The CMake target the project links against. Defaults to the dependency
  // name when the manifest did not specify one.
  //
  std::string link_target;

  //
  // Lockfile provenance.
  //
  std::string source_url;    // git URL, or conan/vcpkg package ref
  std::string requested_ref; // tag/branch the user asked for
  std::string resolved_rev;  // exact commit (git only)
};

} // namespace Tibs::Package
