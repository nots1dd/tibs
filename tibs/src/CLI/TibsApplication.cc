#include <Tibs/CLI/TibsApplication.hpp>

#include <iostream>
#include <string>
#include <vector>

#include <CLI/CLI.hpp>

#include <Melon/CLI/CLIApplication.hpp>
#include <Melon/Diagnostics/ANSI.hpp>

#include <Tibs/About.hpp>
#include <Tibs/CLI/TibsFormatter.hpp>
#include <Tibs/Console.hpp>
#include <Tibs/Error.hpp>
#include <Tibs/Package/Cache.hpp>
#include <Tibs/Package/CacheManager.hpp>
#include <Tibs/Package/ConanSource.hpp>
#include <Tibs/Package/DependencySource.hpp>
#include <Tibs/Package/GitSource.hpp>
#include <Tibs/Package/Lockfile.hpp>
#include <Tibs/Package/Resolver.hpp>
#include <Tibs/Package/VcpkgSource.hpp>
#include <Tibs/Package/Vendor.hpp>
#include <Tibs/Project/BuildDriver.hpp>
#include <Tibs/Project/Doctor.hpp>
#include <Tibs/Project/Format.hpp>
#include <Tibs/Project/Lifecycle.hpp>
#include <Tibs/Project/Manifest.hpp>
#include <Tibs/Project/Scaffold.hpp>
#include <Tibs/Project/Workspace.hpp>
#include <Tibs/Version.hpp>

namespace Tibs
{

namespace
{

using Project::BuildDriver;
using Project::BuildOptions;
using Project::Format;
using Project::Lifecycle;
using Project::Manifest;
using Project::Scaffold;
using Project::Workspace;

//
// Options bound to `tibs add`, shared between parsing and spec construction.
//
struct AddArgs
{
  std::string name;
  std::string git;
  std::string tag;
  std::string rev;
  std::string path;
  std::string conan;
  std::string vcpkg;
  std::string link;
  bool        system = false;
};

auto build_spec(const AddArgs& args) -> Package::DependencySpec
{
  int selectors = 0;
  selectors += args.git.empty() ? 0 : 1;
  selectors += args.path.empty() ? 0 : 1;
  selectors += args.conan.empty() ? 0 : 1;
  selectors += args.vcpkg.empty() ? 0 : 1;
  selectors += args.system ? 1 : 0;

  if (selectors == 0)
  {
    throw TibsError("`tibs add " + args.name +
                    "` needs a source: --git, --path, --system, --conan or --vcpkg");
  }

  if (selectors > 1)
  {
    throw TibsError("`tibs add " + args.name + "` got multiple sources; pick exactly one");
  }

  Package::DependencySpec spec;
  spec.name        = args.name;
  spec.link_target = args.link;

  if (!args.git.empty())
  {
    spec.kind    = Package::SourceKind::Git;
    spec.git_url = args.git;
    spec.git_tag = args.tag;
    spec.git_rev = args.rev;
  }
  else if (!args.path.empty())
  {
    spec.kind = Package::SourceKind::Path;
    spec.path = args.path;
  }
  else if (!args.conan.empty())
  {
    spec.kind        = Package::SourceKind::Conan;
    spec.package_ref = args.conan;
  }
  else if (!args.vcpkg.empty())
  {
    spec.kind        = Package::SourceKind::Vcpkg;
    spec.package_ref = args.vcpkg;
  }
  else
  {
    spec.kind = Package::SourceKind::System;
  }

  return spec;
}

auto confirm(const std::string& prompt) -> bool
{
  std::cerr << prompt << " [y/N] ";

  std::string answer;
  std::getline(std::cin, answer);

  return answer == "y" || answer == "Y" || answer == "yes";
}

//
// Render `tibs cache list`: the tibs cache first (one block per package with
// version, size, location and usage), then a section per native package
// manager found on the system (conan cache, vcpkg installed trees) with their
// own statistics. Writes to stdout (it is data the user may pipe), colouring
// labels via the shared Console palette.
//
auto print_cache_list() -> void
{
  using Package::CacheManager;

  const auto entries = CacheManager::entries();

  std::cout << Console::dim("cache: ") << Package::Cache::git_root().string() << "\n\n";

  if (entries.empty())
  {
    std::cout << "  (cache is empty)\n";
  }

  const auto label = [](std::string_view text) { return Console::dim(text); };

  std::uintmax_t total = 0;

  for (const auto& entry : entries)
  {
    total += entry.size;

    const std::string version = !entry.ref.empty()
                                  ? entry.ref
                                  : (entry.commit.empty() ? std::string{"-"}
                                                          : entry.commit.substr(0, 12));

    std::cout << "  " << Console::paint(Melon::ANSI::Cyan, entry.name) << "  "
              << label(version);

    if (!entry.on_disk)
    {
      std::cout << "  " << Console::paint(Melon::ANSI::Yellow, "(missing on disk)");
    }

    std::cout << '\n';

    if (!entry.commit.empty())
    {
      std::cout << "    " << label("commit   ") << entry.commit.substr(0, 12) << '\n';
    }

    std::cout << "    " << label("size     ") << CacheManager::human_size(entry.size) << '\n';

    std::cout << "    " << label("used by  ") << entry.consumers.size()
              << (entry.consumers.size() == 1 ? " project" : " projects");
    if (!entry.consumers.empty())
    {
      std::cout << ' ' << label("(" + entry.consumers.front() +
                                (entry.consumers.size() > 1 ? ", …" : "") + ")");
    }
    std::cout << '\n';

    std::cout << "    " << label("path     ") << entry.path.string() << "\n\n";
  }

  if (!entries.empty())
  {
    std::cout << "  " << entries.size() << (entries.size() == 1 ? " package · " : " packages · ")
              << CacheManager::human_size(total) << " total\n";
  }

  //
  // Native package-manager caches: the same listing shape as the tibs cache,
  // one section per tool found on the system.
  //
  const auto print_native = [&label](const std::vector<Package::NativeCacheEntry>& native)
  {
    if (native.empty())
    {
      std::cout << "  (cache is empty)\n";
      return;
    }

    std::uintmax_t native_total = 0;

    for (const auto& entry : native)
    {
      native_total += entry.size;

      std::cout << "  " << Console::paint(Melon::ANSI::Cyan, entry.name) << "  "
                << label(entry.version.empty() ? std::string{"-"} : entry.version) << '\n';
      std::cout << "    " << label("size     ") << CacheManager::human_size(entry.size) << '\n';
      std::cout << "    " << label("path     ") << entry.path.string() << "\n\n";
    }

    std::cout << "  " << native.size() << (native.size() == 1 ? " package · " : " packages · ")
              << CacheManager::human_size(native_total) << " total\n";
  };

  std::cout << '\n';

  if (Package::ConanSource::available())
  {
    std::cout << Console::dim("conan cache: ") << Package::ConanSource::home().string() << "\n\n";
    print_native(Package::ConanSource::entries());
  }
  else
  {
    std::cout << "  " << label("conan: not installed") << '\n';
  }

  std::cout << '\n';

  if (Package::VcpkgSource::available())
  {
    std::cout << Console::dim("vcpkg installed trees") << "  " << label("(per-port sizes are best-effort)") << "\n\n";
    print_native(Package::VcpkgSource::entries());
  }
  else
  {
    std::cout << "  " << label("vcpkg: not installed") << '\n';
  }
}

} // namespace

auto TibsApplication::run(int argc, char** argv) -> int
{
  CLI::App app{std::string(About::kProjectTagline), "tibs"};

  auto formatter = std::make_shared<TibsFormatter>();
  app.formatter(formatter);

  //
  // Pre-scan for presentation-only flags so they take effect before CLI11
  // processes --help (which fires eagerly and ignores the rest of argv). This
  // mirrors melon's CLIApplication.
  //
  for (int i = 1; i < argc; ++i)
  {
    const std::string_view arg{argv[i]};

    if (arg == "melon")
    {
      break; // everything past the melon subcommand belongs to melon
    }
    if (arg == "--no-banner")
    {
      formatter->set_show_banner(false);
    }
    else if (arg == "--no-color")
    {
      formatter->set_color(false);
      Console::set_enabled(false);
    }
    else if (arg == "--ascii")
    {
      formatter->set_unicode(false);
      Console::set_unicode(false);
    }
  }

  app.set_version_flag("--version,-V", About::version_line(), "Print the tibs version and exit");
  app.require_subcommand(0, 1);

  // Global presentation flags (listed in help; effect applied in the pre-scan).
  bool no_color  = false;
  bool ascii     = false;
  bool no_banner = false;
  app.add_flag("--no-color", no_color, "Disable ANSI colours in output and help");
  app.add_flag("--ascii", ascii, "Disable Unicode rendering in help");
  app.add_flag("--no-banner", no_banner, "Suppress the project banner in --help output");

  int result = 0;

  // ---- melon transpiler (forwarded verbatim) ----
  auto* cmd_melon = app.add_subcommand(
    "melon", "Run the melon transpiler directly (lex/parse/ast/sema/graph/backend/explain)");
  cmd_melon->prefix_command(); // capture everything after `melon` untouched
  //
  // Drop CLI11's auto help flag on this subcommand so `-h`/`--help` (and
  // `--version`, etc.) aren't intercepted here — they belong to melon. With the
  // flag gone, prefix_command forwards them verbatim and melon renders its own
  // full help, identical to `melon -h`.
  //
  cmd_melon->set_help_flag();
  cmd_melon->callback(
    [&]
    {
      std::vector<std::string> forwarded{"melon"};
      const auto&              rest = cmd_melon->remaining();
      forwarded.insert(forwarded.end(), rest.begin(), rest.end());

      std::vector<char*> argv_view;
      argv_view.reserve(forwarded.size() + 1);
      for (auto& token : forwarded)
      {
        argv_view.push_back(token.data());
      }
      argv_view.push_back(nullptr);

      Melon::CLIApplication melon_app;
      result = melon_app.run(static_cast<int>(forwarded.size()), argv_view.data());
    });

  // ---- lifecycle ----
  auto* cmd_new = app.add_subcommand("new", "Create a new tibs project in a new directory");
  std::string new_name;
  cmd_new->add_option("name", new_name, "Project (and directory) name")->required();
  cmd_new->callback(
    [&]
    {
      Scaffold::create_new(new_name);
    });

  auto* cmd_init = app.add_subcommand("init", "Initialise a tibs project in the current directory");
  cmd_init->callback(
    [&]
    {
      Scaffold::init_here();
    });

  auto* cmd_clean = app.add_subcommand("clean", "Remove the build directory");
  cmd_clean->callback(
    [&]
    {
      Lifecycle::clean(Workspace::discover());
    });

  auto* cmd_destroy = app.add_subcommand("destroy", "Tear down all tibs-generated artifacts");
  bool destroy_yes = false;
  cmd_destroy->add_flag("--yes,-y", destroy_yes, "Skip the confirmation prompt");
  cmd_destroy->callback(
    [&]
    {
      const auto workspace = Workspace::discover();

      if (!destroy_yes &&
          !confirm("Remove build/, generated CMakeLists.txt, tibs.lock and deps/ in '" +
                   workspace.root.string() + "'?"))
      {
        Console::info("aborted");

        return;
      }

      Lifecycle::destroy(workspace);
    });

  // ---- build / run / test ----
  auto* cmd_build = app.add_subcommand("build", "Resolve dependencies and build the project");
  bool build_release = false;
  cmd_build->add_flag("--release", build_release, "Build in release configuration");
  cmd_build->callback(
    [&]
    {
      const auto workspace = Workspace::discover();
      const auto manifest  = Manifest::load(workspace.manifest_path);
      BuildDriver::build(workspace, manifest, BuildOptions{.release = build_release});
    });

  auto* cmd_run = app.add_subcommand("run", "Build then run the project's executable");
  bool run_release = false;
  cmd_run->add_flag("--release", run_release, "Build in release configuration");
  std::vector<std::string> run_args;
  cmd_run->add_option("args", run_args, "Arguments forwarded to the program");
  cmd_run->callback(
    [&]
    {
      const auto workspace = Workspace::discover();
      const auto manifest  = Manifest::load(workspace.manifest_path);
      result = BuildDriver::run(workspace, manifest, BuildOptions{.release = run_release}, run_args);
    });

  auto* cmd_test = app.add_subcommand("test", "Build then run the project's tests (ctest)");
  bool test_release = false;
  cmd_test->add_flag("--release", test_release, "Build in release configuration");
  cmd_test->callback(
    [&]
    {
      const auto workspace = Workspace::discover();
      const auto manifest  = Manifest::load(workspace.manifest_path);
      result = BuildDriver::test(workspace, manifest, BuildOptions{.release = test_release});
    });

  // ---- dependencies ----
  auto*   cmd_add = app.add_subcommand("add", "Add a dependency to tibs.toml");
  AddArgs add_args;
  cmd_add->add_option("name", add_args.name, "Dependency name")->required();
  cmd_add->add_option("--git", add_args.git, "Git repository URL");
  cmd_add->add_option("--tag", add_args.tag, "Git tag or branch");
  cmd_add->add_option("--rev", add_args.rev, "Exact git commit");
  cmd_add->add_option("--path", add_args.path, "Local path dependency");
  cmd_add->add_option("--conan", add_args.conan, "Conan package reference");
  cmd_add->add_option("--vcpkg", add_args.vcpkg, "vcpkg port name");
  cmd_add->add_option("--link", add_args.link, "CMake target to link (e.g. fmt::fmt)");
  cmd_add->add_flag("--system", add_args.system, "Resolve via find_package");
  cmd_add->callback(
    [&]
    {
      const auto workspace = Workspace::discover();
      auto       manifest  = Manifest::load(workspace.manifest_path);
      const auto spec      = build_spec(add_args);

      //
      // conan/vcpkg deps are validated up front: the native tool must be
      // installed (the dep kind is a promise about where the package comes
      // from), and a package missing from its cache is installed right away.
      // Any failure aborts the add before tibs.toml is touched.
      //
      if (spec.kind == Package::SourceKind::Conan || spec.kind == Package::SourceKind::Vcpkg)
      {
        const bool conan = spec.kind == Package::SourceKind::Conan;
        const auto label = std::string(conan ? "conan" : "vcpkg");

        const auto available = conan ? Package::ConanSource::available()
                                     : Package::VcpkgSource::available();

        if (!available)
        {
          throw TibsError(label + " is not installed on this system; cannot add '" + spec.name +
                          "' as a " + label + " dependency");
        }

        const auto cached = conan ? Package::ConanSource::find(spec.package_ref).has_value()
                                  : Package::VcpkgSource::find(spec.package_ref).has_value();

        if (!cached)
        {
          const auto installed = conan ? Package::ConanSource::install(spec.package_ref)
                                       : Package::VcpkgSource::install(spec.package_ref);

          if (!installed)
          {
            throw TibsError("failed to install '" + spec.package_ref + "' via " + label);
          }
        }
      }

      std::erase_if(manifest.dependencies,
                    [&](const auto& dependency) { return dependency.name == spec.name; });
      manifest.dependencies.push_back(spec);

      //
      // Resolve (and pin) before saving: unchanged deps reuse their locked
      // pins, so this skips the network for them. A resolution failure aborts
      // the add — tibs.toml and the dep list stay exactly as they were.
      //
      const auto locked = Package::Lockfile::read(workspace.lockfile_path);
      const auto resolved =
        Package::Resolver::resolve(manifest.dependencies, workspace.root, locked);

      manifest.save(workspace.manifest_path);
      Package::Lockfile::write(workspace.lockfile_path, resolved);

      Console::status("Added", spec.name + " (" + std::string(Package::to_string(spec.kind)) + ")");
      Console::status("Locked", std::to_string(resolved.size()) +
                                  (resolved.size() == 1 ? " package" : " packages") +
                                  " → tibs.lock");
    });

  auto* cmd_remove = app.add_subcommand("remove", "Remove a dependency from tibs.toml");
  std::string remove_name;
  cmd_remove->add_option("name", remove_name, "Dependency name")->required();
  cmd_remove->callback(
    [&]
    {
      const auto workspace = Workspace::discover();
      auto       manifest  = Manifest::load(workspace.manifest_path);

      const auto removed =
        std::erase_if(manifest.dependencies,
                      [&](const auto& dependency) { return dependency.name == remove_name; });

      if (removed == 0)
      {
        throw TibsError("no dependency named '" + remove_name + "' in tibs.toml");
      }

      manifest.save(workspace.manifest_path);
      Console::status("Removed", remove_name);
    });

  auto* cmd_update = app.add_subcommand("update", "Re-resolve dependencies and refresh tibs.lock");
  cmd_update->callback(
    [&]
    {
      const auto workspace = Workspace::discover();
      const auto manifest  = Manifest::load(workspace.manifest_path);

      const auto resolved = Package::Resolver::resolve(manifest.dependencies, workspace.root);
      Package::Lockfile::write(workspace.lockfile_path, resolved);

      Console::status("Locked", std::to_string(resolved.size()) + " package(s) → tibs.lock");
    });

  auto* cmd_tree = app.add_subcommand("tree", "Print the resolved dependency graph");
  cmd_tree->callback(
    [&]
    {
      const auto workspace = Workspace::discover();
      const auto manifest  = Manifest::load(workspace.manifest_path);

      //
      // Prefer the lockfile: it already holds the fully resolved, pinned set, so
      // `tree` is an instant local read. We only fall back to a (networked)
      // resolve when there is no lock yet — and persist it so the next call is
      // fast too. (Previously `tree` always re-resolved, doing a git ls-remote
      // per dependency on every invocation.)
      //
      auto resolved = Package::Lockfile::read(workspace.lockfile_path);

      if (resolved.empty() && !manifest.dependencies.empty())
      {
        resolved = Package::Resolver::resolve(manifest.dependencies, workspace.root);
        Package::Lockfile::write(workspace.lockfile_path, resolved);
      }

      std::cout << manifest.project.name << " v" << manifest.project.version << '\n';

      for (std::size_t i = 0; i < resolved.size(); ++i)
      {
        const auto&       dep  = resolved[i];
        const bool        last = i + 1 == resolved.size();
        const char* const tee  = last ? "└── " : "├── ";

        std::cout << tee << dep.name << " (" << Package::to_string(dep.kind) << ")";

        if (!dep.requested_ref.empty())
        {
          std::cout << " " << dep.requested_ref;
        }

        if (!dep.resolved_rev.empty())
        {
          std::cout << " @ " << dep.resolved_rev.substr(0, 12);
        }
        else if (dep.requested_ref.empty() && !dep.source_url.empty())
        {
          std::cout << " " << dep.source_url;
        }

        std::cout << '\n';
      }

      if (resolved.empty())
      {
        std::cout << "└── (no dependencies)\n";
      }
    });

  auto* cmd_vendor = app.add_subcommand("vendor", "Materialise dependencies in-tree under deps/");
  cmd_vendor->callback(
    [&]
    {
      const auto workspace = Workspace::discover();
      const auto manifest  = Manifest::load(workspace.manifest_path);

      const auto resolved = Package::Resolver::resolve(manifest.dependencies, workspace.root);
      const auto count    = Package::Vendor::materialize(workspace.root, resolved);
      Package::Lockfile::write(workspace.lockfile_path, resolved);

      Console::status("Vendored", std::to_string(count) + " source dependency(ies) into deps/");
    });

  // ---- cache management ----
  auto* cmd_cache =
    app.add_subcommand("cache", "Inspect and manage the global package cache (~/.tibs)");
  cmd_cache->require_subcommand(0, 1);

  auto* cache_list =
    cmd_cache->add_subcommand("list", "List cached packages with size, location and usage");
  cache_list->alias("ls");
  cache_list->callback([&] { print_cache_list(); });

  auto*       cache_remove = cmd_cache->add_subcommand("remove", "Delete a cached package");
  std::string cache_remove_query;
  bool        cache_remove_global = false;
  cache_remove->add_option("package", cache_remove_query, "Package name, slug or commit prefix")
    ->required();
  cache_remove->add_flag(
    "--global", cache_remove_global,
    "Remove from every cache that has the package (default: ask which when found in multiple)");
  cache_remove->callback(
    [&]
    {
      //
      // A matched cache source: where the package was found and a
      // human-readable summary for the selection prompt.
      //
      struct CacheMatch
      {
        std::string    source; // "tibs" | "conan" | "vcpkg"
        std::string    detail;
        std::uintmax_t size = 0;
      };

      std::vector<CacheMatch> matches;

      //
      // Discover matches across every cache BEFORE deleting anything, so the
      // selective prompt can offer a choice instead of silently picking one.
      //
      if (const auto tibs_hit = Package::CacheManager::find(cache_remove_query))
      {
        matches.push_back({.source = "tibs",
                           .detail = tibs_hit->name + " (" +
                                     Package::CacheManager::human_size(tibs_hit->size) + ")",
                           .size   = tibs_hit->size});
      }

      std::uintmax_t conan_size = 0;
      std::size_t    conan_refs = 0;

      if (Package::ConanSource::available())
      {
        for (const auto& entry : Package::ConanSource::entries())
        {
          if (entry.name == cache_remove_query ||
              entry.name + "/" + entry.version == cache_remove_query)
          {
            conan_size += entry.size;
            ++conan_refs;
          }
        }

        if (conan_refs > 0)
        {
          matches.push_back(
            {.source = "conan",
             .detail = std::to_string(conan_refs) + (conan_refs == 1 ? " ref (" : " refs (") +
                       Package::CacheManager::human_size(conan_size) + ")",
             .size   = conan_size});
        }
      }

      std::uintmax_t vcpkg_size = 0;

      if (Package::VcpkgSource::available())
      {
        for (const auto& entry : Package::VcpkgSource::entries())
        {
          if (entry.name == cache_remove_query)
          {
            vcpkg_size += entry.size;
          }
        }

        if (vcpkg_size > 0)
        {
          matches.push_back({.source = "vcpkg",
                             .detail = Package::CacheManager::human_size(vcpkg_size),
                             .size   = vcpkg_size});
        }
      }

      if (matches.empty())
      {
        throw TibsError("no cached package matching '" + cache_remove_query + "' in any cache");
      }

      //
      // Selective mode: when the package lives in more than one cache, ask
      // which to delete from. --global (or answering 'a') removes from all.
      //
      auto targets = matches;

      if (matches.size() > 1 && !cache_remove_global)
      {
        std::cerr << "  " << Console::dim("'" + cache_remove_query +
                                          "' found in multiple caches:")
                  << '\n';

        for (std::size_t i = 0; i < matches.size(); ++i)
        {
          std::cerr << "    " << i + 1 << ") " << Console::paint(Melon::ANSI::Cyan,
                                                                 matches[i].source)
                    << "  " << Console::dim(matches[i].detail) << '\n';
        }

        std::cerr << "  remove from which? [1-" << matches.size() << ", 'a' for all] ";

        std::string answer;
        std::getline(std::cin, answer);

        if (answer != "a" && answer != "all")
        {
          //
          // EOF (non-interactive) or an invalid choice aborts without deleting
          // anything — the safe default for a destructive operation.
          //
          std::size_t choice = 0;

          try
          {
            choice = answer.empty() ? 0 : std::stoul(answer);
          }
          catch (...)
          {
            choice = 0;
          }

          if (choice < 1 || choice > matches.size())
          {
            Console::info("aborted (use --global to remove from every cache)");

            return;
          }

          targets = {matches[choice - 1]};
        }
      }

      for (const auto& target : targets)
      {
        if (target.source == "tibs")
        {
          const auto removed = Package::CacheManager::remove(cache_remove_query);

          Console::status("Removed", removed->name + " from the tibs cache (" +
                                       Package::CacheManager::human_size(removed->freed) +
                                       " freed)");
        }
        else if (target.source == "conan")
        {
          if (!Package::ConanSource::remove(cache_remove_query))
          {
            throw TibsError("failed to remove '" + cache_remove_query + "' from the conan cache");
          }

          Console::status("Removed", cache_remove_query + " from the conan cache (" +
                                       Package::CacheManager::human_size(target.size) +
                                       " freed)");
        }
        else
        {
          if (!Package::VcpkgSource::remove(cache_remove_query))
          {
            throw TibsError("failed to remove '" + cache_remove_query +
                            "' from the vcpkg installed tree");
          }

          Console::status("Removed", cache_remove_query + " from the vcpkg installed tree (" +
                                       Package::CacheManager::human_size(target.size) +
                                       " freed)");
        }
      }
    });

  auto* cache_clean = cmd_cache->add_subcommand("clean", "Delete every cached package");
  bool  cache_clean_yes = false;
  cache_clean->add_flag("--yes,-y", cache_clean_yes, "Skip the confirmation prompt");
  cache_clean->callback(
    [&]
    {
      const auto total = Package::CacheManager::total_size();

      if (total == 0)
      {
        Console::info("cache is already empty");
        return;
      }

      if (!cache_clean_yes &&
          !confirm("Delete the entire tibs cache (" + Package::CacheManager::human_size(total) +
                   ") at " + Package::Cache::git_root().string() + "?"))
      {
        Console::info("aborted");
        return;
      }

      const auto freed = Package::CacheManager::clean();
      Console::status("Cleaned", Package::CacheManager::human_size(freed) + " freed");
    });

  auto* cache_update =
    cmd_cache->add_subcommand("update", "Re-fetch cached package(s) to the latest commit for their ref");
  std::string cache_update_query;
  cache_update->add_option("package", cache_update_query,
                           "Package to update (default: every git-backed entry)");
  cache_update->callback(
    [&]
    {
      std::size_t updated = 0;
      std::size_t matched = 0;

      for (const auto& entry : Package::CacheManager::entries())
      {
        if (!cache_update_query.empty() && entry.name != cache_update_query)
        {
          continue;
        }

        if (entry.url.empty() || entry.ref.empty())
        {
          continue; // orphan or commit-pinned entry: nothing to "update"
        }

        ++matched;

        const auto fresh = Package::GitSource::fetch(entry.url, entry.ref, /*rev=*/"");

        //
        // Re-record under the fresh commit's checkout, preserving the usage set
        // so `tibs cache list` keeps showing which projects consume this package
        // (record() keys on the checkout path, so a new commit would otherwise
        // start a fresh, consumer-less index row).
        //
        if (entry.consumers.empty())
        {
          Package::CacheManager::record(entry.name, entry.url, entry.ref, fresh.commit,
                                        fresh.path, /*consumer=*/"");
        }
        else
        {
          for (const auto& consumer : entry.consumers)
          {
            Package::CacheManager::record(entry.name, entry.url, entry.ref, fresh.commit,
                                          fresh.path, consumer);
          }
        }

        if (fresh.commit != entry.commit)
        {
          ++updated;
          Console::status("Updated", entry.name + " " + entry.commit.substr(0, 12) + " → " +
                                       fresh.commit.substr(0, 12));
        }
        else
        {
          Console::status("Current", entry.name + " (already at latest " + entry.ref + ")",
                          Melon::ANSI::Blue);
        }
      }

      if (!cache_update_query.empty() && matched == 0)
      {
        throw TibsError("no updatable git package named '" + cache_update_query + "' in the cache");
      }

      Console::status("Done", std::to_string(updated) + " of " + std::to_string(matched) +
                                " package(s) updated");
    });

  // `tibs cache` with no subcommand lists the cache.
  cmd_cache->callback(
    [&]
    {
      if (cmd_cache->get_subcommands().empty())
      {
        print_cache_list();
      }
    });

  // ---- code quality ----
  auto* cmd_fmt = app.add_subcommand("fmt", "Format sources with clang-format");
  cmd_fmt->callback([&] { result = Format::format(Workspace::discover()); });

  auto* cmd_lint = app.add_subcommand("lint", "Lint sources with clang-tidy");
  cmd_lint->callback([&] { result = Format::lint(Workspace::discover()); });

  // ---- environment ----
  auto* cmd_doctor =
    app.add_subcommand("doctor", "Check the toolchain & environment tibs relies on");
  cmd_doctor->callback([&] { result = Project::Doctor::run(); });

  CLI11_PARSE(app, argc, argv);

  if (app.get_subcommands().empty())
  {
    std::cout << app.help();

    return 0;
  }

  return result;
}

} // namespace Tibs
