#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace Tibs::Package
{

//
// Where a dependency comes from. tibs resolves git/path itself (cache +
// lockfile); system/conan/vcpkg bridge to existing ecosystems via the
// generated CMake dependency prelude. See package/README.md.
//
enum class SourceKind
{
  Git,    // fetched from a git URL, pinned by tag/branch/rev
  Path,   // local directory (monorepo / dev override)
  System, // find_package(<name> REQUIRED)
  Conan,  // resolved through Conan
  Vcpkg,  // resolved through vcpkg
};

[[nodiscard]] auto to_string(SourceKind kind) -> std::string_view;

//
// Inverse of to_string: parse a lockfile/manifest source tag back into a
// SourceKind. Returns nullopt for an unrecognised tag.
//
[[nodiscard]] auto from_string(std::string_view tag) -> std::optional<SourceKind>;

//
// A single declared dependency, parsed from [dependencies] in tibs.toml.
// Only the fields relevant to `kind` are populated.
//
struct DependencySpec
{
  std::string name; // map key in [dependencies]

  SourceKind kind = SourceKind::Git;

  // --- git ---
  std::string git_url;
  std::string git_tag; // tag or branch
  std::string git_rev; // exact commit (optional; pins over git_tag)

  // --- path ---
  std::string path;

  // --- conan / vcpkg ---
  std::string package_ref; // e.g. "boost/1.84.0" (conan) or "zlib" (vcpkg)

  // --- common ---
  //
  // CMake target the project links against (e.g. "fmt::fmt"). When empty the
  // resolver falls back to <name> for system/find_package style deps.
  //
  std::string link_target;

  std::vector<std::string> features;
};

} // namespace Tibs::Package
