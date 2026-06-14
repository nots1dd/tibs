#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include <Tibs/Package/DependencySource.hpp>

namespace Tibs::Project
{

//
// [project] table of tibs.toml.
//
struct ProjectMeta
{
  std::string name;
  std::string version  = "0.1.0";
  std::string language = "cpp"; // cpp | c | fortran
  int         cpp_standard = 20;

  //
  // The melon build-graph file describing the project's own targets. tibs runs
  // the melon pipeline on this and emits the CMakeLists.txt.
  //
  std::string build_file = "build.melon";
};

//
// In-memory model of a tibs.toml manifest.
//
struct Manifest
{
  ProjectMeta project;

  std::vector<Package::DependencySpec> dependencies;

  //
  // Build a default manifest for a freshly scaffolded project named `name`.
  //
  [[nodiscard]] static auto scaffold(std::string name) -> Manifest;

  //
  // Parse a tibs.toml from disk. Throws TibsError on missing file or schema
  // violations.
  //
  [[nodiscard]] static auto load(const std::filesystem::path& path) -> Manifest;

  //
  // Serialise back to TOML text (deterministic key ordering).
  //
  [[nodiscard]] auto to_toml() const -> std::string;

  //
  // Write to_toml() to `path`.
  //
  auto save(const std::filesystem::path& path) const -> void;
};

} // namespace Tibs::Project
