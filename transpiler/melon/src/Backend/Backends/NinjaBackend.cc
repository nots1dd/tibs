#include <Melon/Backend/Backends/NinjaBackend.hpp>

#include <filesystem>
#include <sstream>
#include <unordered_set>

#include <Melon/Backend/BackendGraph.hpp>
#include <Melon/Config/Version.hpp>

namespace Melon
{

namespace
{

auto is_linker_flag(const std::string& value) -> bool
{
  return !value.empty() && value.front() == '-';
}

auto linker_arg_for(const std::string& value) -> std::string
{
  if (value.empty())
  {
    return value;
  }

  //
  // already a linker flag (-pthread, -lm) or absolute / relative path to a
  // pre-built archive (./libfoo.a, /opt/lib/libbar.so). Pass verbatim.
  //

  if (is_linker_flag(value) || value.find('/') != std::string::npos)
  {
    return value;
  }

  //
  // `fmt::fmt` style imported-target names: strip the namespace.
  //

  const auto sep = value.rfind("::");

  if (sep != std::string::npos)
  {
    return "-l" + value.substr(sep + 2);
  }

  return "-l" + value;
}

auto join(const std::vector<std::string>& items) -> std::string
{
  std::ostringstream stream;

  for (std::size_t i = 0; i < items.size(); ++i)
  {
    if (i != 0)
    {
      stream << ' ';
    }

    stream << items[i];
  }

  return stream.str();
}

//
// dedupe while preserving insertion order. Visibility propagation can pull
// the same -Iinclude through both A and B; Ninja is happiest with one copy.
//

auto dedupe(std::vector<std::string>& items) -> void
{
  std::unordered_set<std::string> seen;

  std::vector<std::string> kept;

  kept.reserve(items.size());

  for (auto& value : items)
  {
    if (seen.insert(value).second)
    {
      kept.push_back(std::move(value));
    }
  }

  items = std::move(kept);
}

auto target_type_label(TargetType type) -> std::string_view
{
  switch (type)
  {
    case TargetType::Executable:
      return "executable";

    case TargetType::StaticLibrary:
      return "static_library";

    case TargetType::SharedLibrary:
      return "shared_library";

    case TargetType::Interface:
      return "interface";
  }

  return "unknown";
}

//
// destination helpers for install rules. The layout mirrors GNUInstallDirs:
// executables to bin, libraries to lib, headers to include.
//

auto install_dir_for(const BackendTarget& target) -> std::string
{
  return target.type == TargetType::Executable ? "bin" : "lib";
}

} // namespace

auto NinjaBackend::target_output(const BackendTarget& target) const -> std::string
{
  const auto& name = target.output;

  switch (target.type)
  {
    case TargetType::Executable:
      return "$builddir/" + name.generic_string();

    case TargetType::StaticLibrary:
      return "$builddir/lib" + name.generic_string() + ".a";

    case TargetType::SharedLibrary:
      return "$builddir/lib" + name.generic_string() + ".so";

    case TargetType::Interface:
      return target.name;
  }

  return target.name;
}

auto NinjaBackend::source_path(const BackendSourceFile& source) const -> std::string
{
  if (source.generated)
  {
    return "$builddir/" + source.path.generic_string();
  }

  return source.path.generic_string();
}

auto NinjaBackend::compute_effective(const BackendTarget& target, const BackendGraph& graph) const
  -> EffectiveFlags
{
  EffectiveFlags result;

  //
  // own contributions: PRIVATE + PUBLIC + Default apply to self. INTERFACE
  // entries on the target itself are inherited by consumers only.
  //

  auto self_applies = [](Visibility v) -> bool
  {
    return v == Visibility::Public || v == Visibility::Private || v == Visibility::Default;
  };

  auto consumer_inherits = [](Visibility v) -> bool
  {
    return v == Visibility::Public || v == Visibility::Interface;
  };

  auto fold_flags = [&](const auto& items, auto& sink, auto&& render)
  {
    for (const auto& item : items)
    {
      if (self_applies(item.visibility))
      {
        sink.push_back(render(item));
      }
    }
  };

  fold_flags(target.include_dirs, result.includes,
             [](const auto& i) { return "-I" + i.path.generic_string(); });

  fold_flags(target.defines, result.defines, [](const auto& d) { return "-D" + d.value; });

  fold_flags(target.compile_options, result.compile_options, [](const auto& o) { return o.value; });

  fold_flags(target.link_options, result.link_libs, [](const auto& o) { return o.value; });

  fold_flags(target.link_libraries, result.link_libs,
             [](const auto& l) { return linker_arg_for(l.value); });

  //
  // external dependencies discovered via pkg-config: cflags fold into the
  // compile line, libs into the link line.
  //

  for (const auto& external : target.external_dependencies)
  {
    const auto& dependency = graph.dependencies[external.index];

    if (!dependency.found)
    {
      continue;
    }

    if (self_applies(external.visibility))
    {
      result.compile_options.insert(result.compile_options.end(), dependency.cflags.begin(),
                                    dependency.cflags.end());

      result.link_libs.insert(result.link_libs.end(), dependency.libraries.begin(),
                              dependency.libraries.end());
    }
  }

  //
  // pic: position-independent code for this target's own compiles.
  //

  if (target.pic && *target.pic)
  {
    result.compile_options.push_back("-fPIC");
  }

  //
  // transitive contributions: PUBLIC + INTERFACE entries from each direct
  // dep (targets and external dependencies).
  //

  for (const auto& dep : target.dependencies)
  {
    if (!dep.target)
    {
      continue;
    }

    //
    // link order: the dep itself first (so its symbols are available before
    // its transitive libraries), then anything it inherits forward.
    //

    if (dep.target->type != TargetType::Interface)
    {
      result.link_inputs.push_back(target_output(*dep.target));
    }

    for (const auto& include : dep.target->include_dirs)
    {
      if (consumer_inherits(include.visibility))
      {
        result.includes.push_back("-I" + include.path.generic_string());
      }
    }

    for (const auto& define : dep.target->defines)
    {
      if (consumer_inherits(define.visibility))
      {
        result.defines.push_back("-D" + define.value);
      }
    }

    for (const auto& flag : dep.target->compile_options)
    {
      if (consumer_inherits(flag.visibility))
      {
        result.compile_options.push_back(flag.value);
      }
    }

    for (const auto& option : dep.target->link_options)
    {
      if (consumer_inherits(option.visibility))
      {
        result.link_libs.push_back(option.value);
      }
    }

    for (const auto& link : dep.target->link_libraries)
    {
      if (consumer_inherits(link.visibility))
      {
        result.link_libs.push_back(linker_arg_for(link.value));
      }
    }

    for (const auto& external : dep.target->external_dependencies)
    {
      if (!consumer_inherits(external.visibility))
      {
        continue;
      }

      const auto& dependency = graph.dependencies[external.index];

      if (!dependency.found)
      {
        continue;
      }

      result.compile_options.insert(result.compile_options.end(), dependency.cflags.begin(),
                                    dependency.cflags.end());

      result.link_libs.insert(result.link_libs.end(), dependency.libraries.begin(),
                              dependency.libraries.end());
    }
  }

  //
  // language-standard contribution: prepend to compile_options.
  //

  if (target.cxx_standard)
  {
    result.compile_options.insert(result.compile_options.begin(),
                                  "-std=c++" + std::to_string(*target.cxx_standard));
  }

  if (target.c_standard)
  {
    result.compile_options.insert(result.compile_options.begin(),
                                  "-std=c" + std::to_string(*target.c_standard));
  }

  dedupe(result.includes);

  dedupe(result.defines);

  dedupe(result.compile_options);

  dedupe(result.link_libs);

  dedupe(result.link_inputs);

  return result;
}

auto NinjaBackend::emit_rules(std::ostream& stream) const -> void
{
  stream << "ninja_required_version = 1.10\n";

  stream << "builddir = build\n\n";

  stream << "prefix = /usr/local\n\n";

  stream << "cxx = c++\n";

  stream << "cc = cc\n";

  stream << "ar = ar\n\n";

  //
  // compile rules. We use -MMD/-MT/-MF for header dependency tracking; Ninja
  // ingests the .d file via `deps = gcc`.
  //

  stream << "rule cxx_compile\n";

  stream << "  command = $cxx $cflags $defines $includes -MMD -MT $out -MF $out.d -c $in -o $out\n";

  stream << "  depfile = $out.d\n";

  stream << "  deps = gcc\n";

  stream << "  description = CXX $out\n\n";

  stream << "rule cc_compile\n";

  stream << "  command = $cc $cflags $defines $includes -MMD -MT $out -MF $out.d -c $in -o $out\n";

  stream << "  depfile = $out.d\n";

  stream << "  deps = gcc\n";

  stream << "  description = CC $out\n\n";

  stream << "rule link_exe\n";

  stream << "  command = $cxx $in $libs -o $out\n";

  stream << "  description = LINK $out\n\n";

  stream << "rule link_shared\n";

  stream << "  command = $cxx -shared $in $libs -o $out\n";

  stream << "  description = LINK $out\n\n";

  stream << "rule link_static\n";

  stream << "  command = rm -f $out && $ar rcs $out $in\n";

  stream << "  description = AR $out\n\n";

  stream << "rule run_test\n";

  stream << "  command = $in $args\n";

  stream << "  description = TEST $in\n\n";

  stream << "rule install_file\n";

  stream << "  command = install -Dm644 $in $out\n";

  stream << "  description = INSTALL $out\n\n";

  stream << "rule install_exec\n";

  stream << "  command = install -Dm755 $in $out\n";

  stream << "  description = INSTALL $out\n\n";
}

auto NinjaBackend::emit_generates(std::ostream& stream, const BackendGraph& graph) const -> void
{
  for (const auto& rule : graph.generates)
  {
    stream << "rule generate_" << rule.name << "\n";

    stream << "  command = " << rule.command << "\n\n";

    stream << "build";

    for (const auto& output : rule.outputs)
    {
      stream << " $builddir/" << output;
    }

    stream << ": generate_" << rule.name;

    for (const auto& input : rule.inputs)
    {
      std::filesystem::path path{input};

      if (path.is_relative() && !rule.root_dir.empty())
      {
        path = rule.root_dir / path;
      }

      stream << ' ' << path.generic_string();
    }

    stream << "\n\n";
  }
}

auto NinjaBackend::emit_target(std::ostream& stream, const BackendTarget& target,
                               const BackendGraph& graph) const -> void
{
  stream << "# === " << target_type_label(target.type) << ": " << target.name << " ===\n";

  if (target.type == TargetType::Interface)
  {
    //
    // interface targets carry usage requirements only; consumers receive
    // them via the visibility-propagation walk. The phony gives users a
    // `ninja <name>` handle.
    //

    stream << "build " << target.name << ": phony\n\n";

    return;
  }

  if (target.sources.empty())
  {
    stream << "# target '" << target.name << "' has no sources; skipping\n\n";

    return;
  }

  const auto eff = compute_effective(target, graph);

  //
  // per-target variable bindings live above the build statements so each
  // build line stays terse.
  //

  const std::string cflags_var = "cflags_" + target.name;

  const std::string defines_var = "defines_" + target.name;

  const std::string includes_var = "includes_" + target.name;

  const std::string libs_var = "libs_" + target.name;

  stream << cflags_var << " = " << join(eff.compile_options) << '\n';

  stream << defines_var << " = " << join(eff.defines) << '\n';

  stream << includes_var << " = " << join(eff.includes) << '\n';

  stream << libs_var << " = " << join(eff.link_libs) << "\n\n";

  std::vector<std::string> object_files;

  object_files.reserve(target.sources.size());

  for (const auto& source : target.sources)
  {
    const auto src = source_path(source);

    //
    // pick rule by extension. Generated sources keep the declaring
    // project's language routing: .c compiles with cc, everything else cxx.
    //

    const bool is_c = source.path.has_extension() && source.path.extension() == ".c";

    //
    // the object path carries the full source path (build-dir-relative for
    // generated sources) so same-named files in different directories never
    // collide.
    //

    const std::string obj_path = "$builddir/obj/" + target.name + "/" + src + ".o";

    stream << "build " << obj_path << ": " << (is_c ? "cc_compile" : "cxx_compile") << ' ' << src
           << '\n';

    stream << "  cflags = $" << cflags_var << '\n';

    stream << "  defines = $" << defines_var << '\n';

    stream << "  includes = $" << includes_var << "\n\n";

    object_files.push_back(obj_path);
  }

  //
  // link / archive
  //

  const auto output = target_output(target);

  std::vector<std::string> link_inputs = object_files;

  for (const auto& dep_input : eff.link_inputs)
  {
    link_inputs.push_back(dep_input);
  }

  const char* link_rule = nullptr;

  switch (target.type)
  {
    case TargetType::Executable:
      link_rule = "link_exe";
      break;

    case TargetType::StaticLibrary:
      link_rule = "link_static";
      break;

    case TargetType::SharedLibrary:
      link_rule = "link_shared";
      break;

    default:
      break;
  }

  if (!link_rule)
  {
    return;
  }

  stream << "build " << output << ": " << link_rule;

  for (const auto& input : link_inputs)
  {
    stream << ' ' << input;
  }

  stream << '\n';

  //
  // static archives ignore $libs (ar does not link). For shared libraries
  // and executables, pass the propagated link flags.
  //

  if (target.type != TargetType::StaticLibrary)
  {
    stream << "  libs = $" << libs_var << '\n';
  }

  stream << '\n';

  //
  // aliases: emit a phony per alias so `ninja <alias>` resolves to the real
  // output.
  //

  for (const auto& alias : target.aliases)
  {
    stream << "build " << alias << ": phony " << output << "\n\n";
  }

  //
  // default convenience: `ninja <name>` works without typing the path.
  //

  if (output != target.name)
  {
    stream << "build " << target.name << ": phony " << output << "\n\n";
  }
}

auto NinjaBackend::emit_tests(std::ostream& stream, const BackendGraph& graph) const -> void
{
  if (graph.tests.empty())
  {
    return;
  }

  stream << "# === tests ===\n";

  std::vector<std::string> edges;

  for (const auto& test : graph.tests)
  {
    if (!test.run)
    {
      continue;
    }

    const auto edge = "test_" + test.name;

    stream << "build " << edge << ": run_test " << target_output(*test.run) << '\n';

    if (!test.args.empty())
    {
      stream << "  args = " << join(test.args) << '\n';
    }

    stream << '\n';

    edges.push_back(edge);
  }

  stream << "build test: phony " << join(edges) << "\n\n";
}

auto NinjaBackend::emit_install(std::ostream& stream, const BackendGraph& graph) const -> void
{
  std::vector<std::string> edges;

  for (const auto* target : graph.targets)
  {
    if (!target || !target->install || target->type == TargetType::Interface)
    {
      continue;
    }

    const char* rule =
      target->type == TargetType::Executable ? "install_exec" : "install_file";

    const auto destination =
      "$prefix/" + install_dir_for(*target) + "/" + target->output.filename().generic_string();

    //
    // library outputs gain their lib*.a / lib*.so decoration
    //

    std::string output = destination;

    if (target->type == TargetType::StaticLibrary)
    {
      output = "$prefix/lib/lib" + target->output.generic_string() + ".a";
    }
    else if (target->type == TargetType::SharedLibrary)
    {
      output = "$prefix/lib/lib" + target->output.generic_string() + ".so";
    }

    stream << "build " << output << ": " << rule << ' ' << target_output(*target) << "\n\n";

    edges.push_back(output);
  }

  for (const auto& rule : graph.installs)
  {
    for (const auto& file : rule.files)
    {
      std::filesystem::path path{file};

      if (path.is_relative() && !rule.root_dir.empty())
      {
        path = rule.root_dir / path;
      }

      const auto filename = path.filename().generic_string();

      const std::string destination = rule.kind == InstallKind::Headers
                                        ? "$prefix/include/" + filename
                                        : "$prefix/" + rule.dir + "/" + filename;

      stream << "build " << destination << ": install_file " << path.generic_string() << "\n\n";

      edges.push_back(destination);
    }
  }

  if (edges.empty())
  {
    return;
  }

  stream << "build install: phony " << join(edges) << "\n\n";
}

auto NinjaBackend::emit(std::ostream& stream, const BackendGraph& graph) -> void
{
  stream << "# Generated by Melon " << MELON_VERSION_STRING << "\n";

  stream << "# Backend: ninja\n";

  stream << "# Project: " << graph.project_name << "\n\n";

  emit_rules(stream);

  //
  // raw blocks tagged for ninja emit verbatim; every other tag is ignored by
  // construction (that is the documented semantics of raw blocks).
  //

  for (const auto& block : graph.raw_blocks)
  {
    if (block.backend_tag != "ninja")
    {
      continue;
    }

    stream << block.code;

    if (block.code.empty() || block.code.back() != '\n')
    {
      stream << '\n';
    }

    stream << '\n';
  }

  emit_generates(stream, graph);

  for (const auto* target : graph.targets)
  {
    if (target)
    {
      emit_target(stream, *target, graph);
    }
  }

  emit_tests(stream, graph);

  emit_install(stream, graph);

  //
  // default build: the real target outputs only — `test` and `install` are
  // opt-in phony edges, not part of a bare `ninja` run.
  //

  std::vector<std::string> defaults;

  for (const auto* target : graph.targets)
  {
    if (target && target->type != TargetType::Interface && !target->sources.empty())
    {
      defaults.push_back(target_output(*target));
    }
  }

  if (!defaults.empty())
  {
    stream << "default " << join(defaults) << '\n';
  }
}

} // namespace Melon
