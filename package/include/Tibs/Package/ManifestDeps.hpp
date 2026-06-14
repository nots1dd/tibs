#pragma once

#include <filesystem>
#include <vector>

#include <Tibs/Package/DependencySource.hpp>

namespace Tibs::Package
{

//
// Parse the [dependencies] table of a tibs.toml into DependencySpecs. Lives in
// the package layer (not project) so the resolver can read transitive
// manifests without a project->package->project dependency cycle. The project
// layer's Manifest::load delegates its [dependencies] parsing here too.
//
// Throws TibsError on a malformed dependency entry. A manifest with no
// [dependencies] table yields an empty vector.
//
[[nodiscard]] auto read_dependencies(const std::filesystem::path& manifest_path)
  -> std::vector<DependencySpec>;

} // namespace Tibs::Package
