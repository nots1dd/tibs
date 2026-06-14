#include <Tibs/Project/Manifest.hpp>

#include <algorithm>
#include <fstream>
#include <sstream>

#include <toml++/toml.hpp>

#include <Tibs/Error.hpp>
#include <Tibs/Package/ManifestDeps.hpp>

namespace Tibs::Project
{

using Package::DependencySpec;
using Package::SourceKind;

namespace
{

//
// Render a single dependency back to an inline-table TOML line. Key ordering is
// fixed so identical manifests round-trip to byte-identical output. The inverse
// (parsing) lives in the package layer's read_dependencies().
//
auto dependency_to_toml(const DependencySpec& spec) -> std::string
{
  std::ostringstream out;

  const auto quote = [](const std::string& value) { return "\"" + value + "\""; };

  out << spec.name << " = { ";

  std::vector<std::string> fields;

  switch (spec.kind)
  {
    case SourceKind::Git:
      fields.push_back("git = " + quote(spec.git_url));
      if (!spec.git_tag.empty())
      {
        fields.push_back("tag = " + quote(spec.git_tag));
      }
      if (!spec.git_rev.empty())
      {
        fields.push_back("rev = " + quote(spec.git_rev));
      }
      break;

    case SourceKind::Path:
      fields.push_back("path = " + quote(spec.path));
      break;

    case SourceKind::System:
      fields.push_back("system = true");
      break;

    case SourceKind::Conan:
      fields.push_back("conan = " + quote(spec.package_ref));
      break;

    case SourceKind::Vcpkg:
      fields.push_back("vcpkg = " + quote(spec.package_ref));
      break;
  }

  if (!spec.link_target.empty())
  {
    fields.push_back("link = " + quote(spec.link_target));
  }

  if (!spec.features.empty())
  {
    std::ostringstream feats;
    feats << "features = [";
    for (std::size_t i = 0; i < spec.features.size(); ++i)
    {
      feats << (i == 0 ? "" : ", ") << quote(spec.features[i]);
    }
    feats << "]";
    fields.push_back(feats.str());
  }

  for (std::size_t i = 0; i < fields.size(); ++i)
  {
    out << (i == 0 ? "" : ", ") << fields[i];
  }

  out << " }";

  return out.str();
}

} // namespace

auto Manifest::scaffold(std::string name) -> Manifest
{
  Manifest manifest;
  manifest.project.name = std::move(name);

  return manifest;
}

auto Manifest::load(const std::filesystem::path& path) -> Manifest
{
  if (!std::filesystem::exists(path))
  {
    throw TibsError("no manifest found at '" + path.string() +
                    "' (run `tibs init` or `tibs new`)");
  }

  toml::table root;

  try
  {
    root = toml::parse_file(path.string());
  }
  catch (const toml::parse_error& error)
  {
    throw TibsError("failed to parse '" + path.string() + "': " + std::string(error.description()));
  }

  const auto* project = root.get_as<toml::table>("project");

  if (project == nullptr)
  {
    throw TibsError("manifest '" + path.string() + "' is missing the [project] table");
  }

  Manifest manifest;

  if (const auto* name = (*project)["name"].as_string())
  {
    manifest.project.name = name->get();
  }
  else
  {
    throw TibsError("[project] is missing required key 'name'");
  }

  manifest.project.version      = (*project)["version"].value_or(manifest.project.version);
  manifest.project.language     = (*project)["language"].value_or(manifest.project.language);
  manifest.project.cpp_standard = static_cast<int>(
    (*project)["cpp_standard"].value_or<std::int64_t>(manifest.project.cpp_standard));
  manifest.project.build_file = (*project)["build"].value_or(manifest.project.build_file);

  //
  // Dependency parsing is shared with the resolver (transitive manifests) and
  // lives in the package layer.
  //
  manifest.dependencies = Package::read_dependencies(path);

  return manifest;
}

auto Manifest::to_toml() const -> std::string
{
  std::ostringstream out;

  out << "[project]\n";
  out << "name = \"" << project.name << "\"\n";
  out << "version = \"" << project.version << "\"\n";
  out << "language = \"" << project.language << "\"\n";
  out << "cpp_standard = " << project.cpp_standard << "\n";
  out << "build = \"" << project.build_file << "\"\n";

  out << "\n[dependencies]\n";

  //
  // Sorted by name so the manifest is deterministic regardless of the order
  // dependencies were added (and so it round-trips through TOML parsing, which
  // does not preserve insertion order). Mirrors Cargo's behaviour.
  //
  std::vector<DependencySpec> sorted = dependencies;
  std::sort(sorted.begin(), sorted.end(),
            [](const auto& a, const auto& b) { return a.name < b.name; });

  for (const auto& dependency : sorted)
  {
    out << dependency_to_toml(dependency) << "\n";
  }

  return out.str();
}

auto Manifest::save(const std::filesystem::path& path) const -> void
{
  std::ofstream stream(path);

  if (!stream)
  {
    throw TibsError("failed to write manifest '" + path.string() + "'");
  }

  stream << to_toml();
}

} // namespace Tibs::Project
