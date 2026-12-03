#include <Tibs/Package/Resolver.hpp>

#include <optional>
#include <set>
#include <unordered_map>

#include <Melon/Diagnostics/ANSI.hpp>

#include <Tibs/Console.hpp>
#include <Tibs/Error.hpp>
#include <Tibs/Package/Cache.hpp>
#include <Tibs/Package/CacheManager.hpp>
#include <Tibs/Package/ConanSource.hpp>
#include <Tibs/Package/GitSource.hpp>
#include <Tibs/Package/ManifestDeps.hpp>
#include <Tibs/Package/VcpkgSource.hpp>

namespace Tibs::Package
{

namespace
{

auto default_link_target(const DependencySpec& spec) -> std::string
{
  return spec.link_target.empty() ? spec.name : spec.link_target;
}

auto has_file(const std::filesystem::path& dir, const char* name) -> bool
{
  std::error_code ec;

  return std::filesystem::exists(dir / name, ec);
}

//
// Identity string used for conflict detection: two specs with the same name
// must resolve to the same identity or the graph is contradictory.
//
auto identity(const ResolvedDependency& dep) -> std::string
{
  return std::string(to_string(dep.kind)) + "|" + dep.source_url + "|" + dep.resolved_rev;
}

//
// Cheap identity of the declared spec itself, computable without any
// resolution work (and, crucially, without network round-trips). Lets the walk
// skip re-resolving a dependency when a diamond edge reaches it a second time
// with the identical spec.
//
auto spec_key(const DependencySpec& spec) -> std::string
{
  switch (spec.kind)
  {
    case SourceKind::Git:
      return "git|" + spec.git_url + "|" + spec.git_tag + "|" + spec.git_rev;
    case SourceKind::Path: return "path|" + spec.path;
    case SourceKind::System: return "system";
    case SourceKind::Conan: return "conan|" + spec.package_ref;
    case SourceKind::Vcpkg: return "vcpkg|" + spec.package_ref;
  }

  return {};
}

//
// Resolve a single spec to a concrete dependency (fetch / canonicalise /
// record). Does not recurse. `pinned_rev` (from the lockfile) is used as the
// commit when the spec itself did not pin one, letting an unchanged git dep
// reuse its locked commit instead of querying the remote.
//
auto resolve_one(const DependencySpec& spec, const std::filesystem::path& base_dir,
                 const std::string& pinned_rev) -> ResolvedDependency
{
  ResolvedDependency dep;
  dep.name        = spec.name;
  dep.kind        = spec.kind;
  dep.link_target = default_link_target(spec);

  switch (spec.kind)
  {
    case SourceKind::Git:
    {
      if (spec.git_url.empty())
      {
        throw TibsError("git dependency '" + spec.name + "' is missing a URL");
      }

      const auto& rev = spec.git_rev.empty() ? pinned_rev : spec.git_rev;

      const auto checkout = GitSource::fetch(spec.git_url, spec.git_tag, rev);

      dep.source_path      = checkout.path;
      dep.resolved_rev     = checkout.commit;
      dep.source_url       = spec.git_url;
      dep.requested_ref    = spec.git_tag;
      dep.is_cmake_project = has_file(checkout.path, "CMakeLists.txt");
      break;
    }

    case SourceKind::Path:
    {
      const auto resolved = std::filesystem::weakly_canonical(base_dir / spec.path);

      std::error_code ec;
      if (!std::filesystem::exists(resolved, ec))
      {
        throw TibsError("path dependency '" + spec.name + "' not found at '" + resolved.string() +
                        "'");
      }

      dep.source_path      = resolved;
      dep.source_url       = resolved.string();
      dep.is_cmake_project = has_file(resolved, "CMakeLists.txt");
      break;
    }

    case SourceKind::System:
      //
      // Prefer a tibs-managed copy over the system one: if the same package is
      // already in the .tibs cache as a buildable CMake project, build against
      // that instead of find_package. The dep stays kind == System (the lock
      // records the declared intent); the prelude notices source_path and emits
      // add_subdirectory rather than find_package.
      //
      if (auto cached = CacheManager::find_by_name(spec.name))
      {
        dep.source_path      = cached->path;
        dep.is_cmake_project = cached->is_cmake_project;

        Console::status("Preferring", spec.name + " from .tibs cache over system",
                        Melon::ANSI::Cyan);
      }
      break;

    case SourceKind::Conan:
      //
      // Explicitly declared as a conan dep: probe the local conan cache first.
      // When the package is already there, its package folder is wired straight
      // into the build (no conan install step); otherwise the prelude falls
      // back to find_package.
      //
      dep.source_url = spec.package_ref;

      if (const auto folder = ConanSource::find(spec.package_ref))
      {
        dep.source_path = *folder;

        Console::status("Found", spec.name + " in the conan cache", Melon::ANSI::Cyan);
      }
      break;

    case SourceKind::Vcpkg:
      //
      // Same for vcpkg: an already-installed port is used from the vcpkg
      // installed tree when it can be located.
      //
      dep.source_url = spec.package_ref;

      if (const auto folder = VcpkgSource::find(spec.package_ref))
      {
        dep.source_path = *folder;

        Console::status("Found", spec.name + " in the vcpkg installed tree", Melon::ANSI::Cyan);
      }
      break;
  }

  return dep;
}

//
// Depth-first resolution with post-order emission (dependencies before
// dependents), name-based dedup and recursion-stack cycle detection.
//
class Walk
{
public:
  auto run(const std::vector<DependencySpec>& direct, const std::filesystem::path& root,
           const std::vector<ResolvedDependency>& locked) -> std::vector<ResolvedDependency>
  {
    m_root = root;

    for (const auto& pin : locked)
    {
      m_locked.emplace(pin.name, &pin);
    }

    for (const auto& spec : direct)
    {
      visit(spec, root);
    }

    return std::move(m_ordered);
  }

private:
  //
  // The commit recorded for `spec` in a prior lockfile, when the spec is
  // unchanged (same kind/url/requested ref). Empty means "no usable pin" —
  // either there is no lock entry or the spec drifted, so we must re-resolve
  // from the network.
  //
  auto pinned_rev_for(const DependencySpec& spec) const -> std::string
  {
    if (spec.kind != SourceKind::Git)
    {
      return {};
    }

    const auto it = m_locked.find(spec.name);

    if (it == m_locked.end())
    {
      return {};
    }

    const auto& pin = *it->second;

    if (pin.kind != SourceKind::Git || pin.source_url != spec.git_url ||
        pin.requested_ref != spec.git_tag)
    {
      return {};
    }

    return pin.resolved_rev;
  }

  //
  // A source dep that has been vendored into <root>/deps/<name> is used
  // straight from the tree — no fetch, no cache — so vendored projects build
  // fully offline. The committed snapshot is the pin; resolved_rev is left
  // empty (the sources themselves are authoritative).
  //
  auto try_vendored(const DependencySpec& spec) -> std::optional<ResolvedDependency>
  {
    if (spec.kind != SourceKind::Git && spec.kind != SourceKind::Path)
    {
      return std::nullopt;
    }

    const auto vendored = m_root / "deps" / spec.name;

    std::error_code ec;
    if (!std::filesystem::is_directory(vendored, ec))
    {
      return std::nullopt;
    }

    ResolvedDependency dep;
    dep.name             = spec.name;
    dep.kind             = spec.kind;
    dep.link_target      = default_link_target(spec);
    dep.source_path      = vendored;
    dep.is_cmake_project = has_file(vendored, "CMakeLists.txt");
    dep.source_url       = spec.kind == SourceKind::Git ? spec.git_url : vendored.string();
    dep.requested_ref    = spec.git_tag;

    return dep;
  }

  auto visit(const DependencySpec& spec, const std::filesystem::path& base_dir) -> void
  {
    if (m_stack.contains(spec.name))
    {
      throw TibsError("dependency cycle detected through '" + spec.name + "'");
    }

    //
    // Diamond fast-path: an identical spec was already fully resolved. Skip the
    // whole resolution — including its git ls-remote network round-trip — which
    // would otherwise repeat once per incoming edge.
    //
    const auto key = spec_key(spec);

    if (const auto completed = m_completed.find(spec.name);
        completed != m_completed.end() && completed->second.spec_key == key)
    {
      return;
    }

    auto vendored = try_vendored(spec);
    auto resolved = vendored.has_value() ? std::move(*vendored)
                                         : resolve_one(spec, base_dir, pinned_rev_for(spec));

    //
    // Record cache provenance + usage for git deps served from the global cache
    // (not vendored copies, which live in the project tree). Powers `tibs cache`
    // and the prefer-.tibs-over-system rule above.
    //
    if (!vendored.has_value() && resolved.kind == SourceKind::Git &&
        !resolved.source_path.empty() && !resolved.resolved_rev.empty())
    {
      CacheManager::record(resolved.name, resolved.source_url, resolved.requested_ref,
                           resolved.resolved_rev, resolved.source_path, m_root.string());
    }

    if (const auto existing = m_completed.find(spec.name); existing != m_completed.end())
    {
      if (existing->second.identity != identity(resolved))
      {
        throw TibsError("conflicting versions requested for dependency '" + spec.name + "'");
      }

      return; // different spec, same pin (e.g. two refs naming the same commit)
    }

    //
    // Recurse into a transitive tibs.toml (source deps only) before recording
    // this node, so children land earlier in the ordering.
    //
    const bool has_manifest =
      !resolved.source_path.empty() && has_file(resolved.source_path, "tibs.toml");

    if (has_manifest)
    {
      m_stack.insert(spec.name);

      const auto children = read_dependencies(resolved.source_path / "tibs.toml");

      for (const auto& child : children)
      {
        visit(child, resolved.source_path);
      }

      m_stack.erase(spec.name);
    }

    m_completed.emplace(spec.name, CompletedPin{.spec_key = key, .identity = identity(resolved)});
    m_ordered.push_back(std::move(resolved));
  }

  //
  // A completed node's dual identity: the declared spec key (drives the diamond
  // fast-path above) and the resolved identity (drives conflict detection).
  //
  struct CompletedPin
  {
    std::string spec_key;
    std::string identity;
  };

  std::filesystem::path                         m_root;
  std::vector<ResolvedDependency>               m_ordered;
  std::unordered_map<std::string, CompletedPin> m_completed; // name -> pin
  std::set<std::string>                         m_stack;     // recursion stack
  std::unordered_map<std::string, const ResolvedDependency*> m_locked; // name -> lock pin
};

} // namespace

auto Resolver::resolve(const std::vector<DependencySpec>& direct,
                       const std::filesystem::path& project_root,
                       const std::vector<ResolvedDependency>& locked)
  -> std::vector<ResolvedDependency>
{
  Walk walk;

  return walk.run(direct, project_root, locked);
}

} // namespace Tibs::Package
