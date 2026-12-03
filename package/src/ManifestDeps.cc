#include <Tibs/Package/ManifestDeps.hpp>

#include <toml++/toml.hpp>

#include <Tibs/Error.hpp>

namespace Tibs::Package
{

namespace
{

//
// Parse one [dependencies] entry. The value is an inline table; the present
// keys select the source kind. Exactly one source selector must be given so an
// ambiguous spec fails loudly instead of silently picking one.
//
auto parse_dependency(const std::string& name, const toml::node& node) -> DependencySpec
{
  const auto* table = node.as_table();

  if (table == nullptr)
  {
    throw TibsError("dependency '" + name +
                    "' must be a table, e.g. { git = \"...\", tag = \"...\" }");
  }

  DependencySpec spec;
  spec.name = name;

  const auto str = [&](const char* key) -> std::string
  {
    if (const auto* value = table->get(key))
    {
      if (const auto* as_str = value->as_string())
      {
        return as_str->get();
      }

      throw TibsError("dependency '" + name + "': key '" + key + "' must be a string");
    }

    return {};
  };

  const std::string git   = str("git");
  const std::string path  = str("path");
  const std::string conan = str("conan");
  const std::string vcpkg = str("vcpkg");
  const bool        system =
    table->get("system") != nullptr && table->get("system")->value_or(false);

  int selectors = 0;
  selectors += git.empty() ? 0 : 1;
  selectors += path.empty() ? 0 : 1;
  selectors += conan.empty() ? 0 : 1;
  selectors += vcpkg.empty() ? 0 : 1;
  selectors += system ? 1 : 0;

  if (selectors == 0)
  {
    throw TibsError("dependency '" + name +
                    "' has no source (expected one of: git, path, system, conan, vcpkg)");
  }

  if (selectors > 1)
  {
    throw TibsError("dependency '" + name + "' has multiple sources; pick exactly one");
  }

  if (!git.empty())
  {
    const std::string tag    = str("tag");
    const std::string branch = str("branch");

    if (!tag.empty() && !branch.empty())
    {
      throw TibsError("dependency '" + name + "': 'tag' and 'branch' are mutually exclusive");
    }

    spec.kind    = SourceKind::Git;
    spec.git_url = git;
    spec.git_tag = tag.empty() ? branch : tag;
    spec.git_rev = str("rev");
  }
  else if (!path.empty())
  {
    spec.kind = SourceKind::Path;
    spec.path = path;
  }
  else if (!conan.empty())
  {
    spec.kind        = SourceKind::Conan;
    spec.package_ref = conan;
  }
  else if (!vcpkg.empty())
  {
    spec.kind        = SourceKind::Vcpkg;
    spec.package_ref = vcpkg;
  }
  else
  {
    spec.kind = SourceKind::System;
  }

  spec.link_target = str("link");

  if (const auto* features = table->get("features"))
  {
    if (const auto* array = features->as_array())
    {
      for (const auto& element : *array)
      {
        if (const auto* as_str = element.as_string())
        {
          spec.features.push_back(as_str->get());
        }
      }
    }
  }

  return spec;
}

} // namespace

auto read_dependencies(const std::filesystem::path& manifest_path) -> std::vector<DependencySpec>
{
  toml::table root;

  try
  {
    root = toml::parse_file(manifest_path.string());
  }
  catch (const toml::parse_error& error)
  {
    throw TibsError("failed to parse '" + manifest_path.string() +
                    "': " + std::string(error.description()));
  }

  std::vector<DependencySpec> dependencies;

  if (const auto* deps = root.get_as<toml::table>("dependencies"))
  {
    for (const auto& [key, value] : *deps)
    {
      dependencies.push_back(parse_dependency(std::string(key.str()), value));
    }
  }

  return dependencies;
}

} // namespace Tibs::Package
