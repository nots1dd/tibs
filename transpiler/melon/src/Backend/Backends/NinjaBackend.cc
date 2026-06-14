#include <Melon/Backend/Backends/NinjaBackend.hpp>

#include <sstream>
#include <unordered_set>

#include <Melon/Backend/BackendGraph.hpp>
#include <Melon/Config/Version.hpp>

namespace Melon
{

namespace
{

//
// CMake variable expansions (`${name}`) and other configure-time idioms
// cannot be evaluated at Melon-time. We pass them through Ninja-style as
// `${name}` — Ninja itself does not expand them, so the user sees the
// unresolved string in the generated file. That is preferable to silently
// losing the entry; build-time errors surface the gap.
//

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
  // `fmt::fmt`, `Threads::Threads` style imported targets are CMake-only.
  // Best-effort: strip the namespace and emit `-l<base>` — the user can swap
  // for a literal library name in source if this is wrong.
  //

  const auto sep = value.rfind("::");

  if (sep != std::string::npos)
  {
    return "-l" + value.substr(sep + 2);
  }

  //
  // bare library name (`pthread`, `m`) → `-lpthread`, `-lm`.
  //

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
// the same -Iinclude through both A and B; CMake collapses duplicates and
// Ninja is happiest the same way.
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

} // namespace

auto NinjaBackend::target_output(const BackendTarget& target) const -> std::string
{
  switch (target.type)
  {
    case TargetType::Executable:
      return "$builddir/" + target.name;

    case TargetType::StaticLibrary:
      return "$builddir/lib" + target.name + ".a";

    case TargetType::SharedLibrary:
      return "$builddir/lib" + target.name + ".so";

    case TargetType::Interface:
      return target.name;
  }

  return target.name;
}

auto NinjaBackend::compute_effective(const BackendTarget& target) const -> EffectiveFlags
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

  for (const auto& include : target.include_dirs)
  {
    if (self_applies(include.visibility))
    {
      result.includes.push_back("-I" + include.path.generic_string());
    }
  }

  for (const auto& define : target.defines)
  {
    if (self_applies(define.visibility))
    {
      result.defines.push_back("-D" + define.value);
    }
  }

  for (const auto& flag : target.compile_options)
  {
    if (self_applies(flag.visibility))
    {
      result.compile_options.push_back(flag.value);
    }
  }

  for (const auto& link : target.link_libraries)
  {
    if (self_applies(link.visibility))
    {
      result.link_libs.push_back(linker_arg_for(link.value));
    }
  }

  //
  // transitive contributions: PUBLIC + INTERFACE entries from each
  // dependency. We do not recurse beyond one hop — CMake's link-interface
  // propagates further, but the existing CycleDetectionPass guarantees
  // termination, and a single hop captures the common case while keeping
  // the implementation tractable. Multi-hop chasing is a known limitation.
  //

  auto consumer_inherits = [](Visibility v) -> bool
  {
    return v == Visibility::Public || v == Visibility::Interface;
  };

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

    for (const auto& link : dep.target->link_libraries)
    {
      if (consumer_inherits(link.visibility))
      {
        result.link_libs.push_back(linker_arg_for(link.value));
      }
    }
  }

  //
  // language-standard contribution: prepend to compile_options. Doing it
  // here keeps the rule generic.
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
}

auto NinjaBackend::emit_skipped_directives(std::ostream& stream, const BackendGraph& graph) -> void
{
  //
  // Inline `# skipped` comments in the .ninja output so the file is
  // self-documenting. The Warning-severity B003 diagnostic for the same
  // events is emitted by NinjaValidationPass before emit() runs — keeping
  // the validation logic in one place rather than two.
  //

  auto skip = [&](const std::string& what) -> void
  { stream << "# skipped (no Ninja equivalent): " << what << '\n'; };

  for (const auto& directive : graph.directives)
  {
    switch (directive.kind)
    {
      case BuildDirectiveKind::Option:
        skip("option " + directive.name);
        break;

      case BuildDirectiveKind::Variable:
        skip("let / standard " + directive.name);
        break;

      case BuildDirectiveKind::Message:
        skip("message");
        break;

      case BuildDirectiveKind::Conditional:
        skip("if/else (configure-time)");
        break;

      case BuildDirectiveKind::NativeBlock:
        skip("raw block (CMake-specific)");
        break;

      case BuildDirectiveKind::Include:
        skip("include " + directive.value);
        break;

      case BuildDirectiveKind::FetchContent:
        skip("fetch_content " + directive.name);
        break;

      case BuildDirectiveKind::Package:
        skip("package " + directive.name);
        break;

      case BuildDirectiveKind::TargetProperty:
        skip("conditional target property on " + directive.target_name);
        break;
    }
  }

  if (!graph.directives.empty())
  {
    stream << '\n';
  }
}

auto NinjaBackend::emit_target(std::ostream& stream, const BackendTarget& target) const -> void
{
  stream << "# === " << target_type_label(target.type) << ": " << target.name << " ===\n";

  if (target.type == TargetType::Interface)
  {
    //
    // interface targets carry usage requirements only. Ninja has no notion
    // of header-only libraries; consumers receive the includes via the
    // visibility-propagation walk above. We emit a phony so users can `ninja
    // <name>` and get the targets that depend on it.
    //

    stream << "build " << target.name << ": phony\n\n";

    return;
  }

  if (!target.native_blocks.empty())
  {
    stream << "# skipped " << target.native_blocks.size()
           << " raw block(s) on target '" << target.name << "'\n";
  }

  if (!target.directives.empty())
  {
    stream << "# skipped " << target.directives.size()
           << " conditional directive(s) on target '" << target.name << "'\n";
  }

  if (target.sources.empty())
  {
    stream << "# target '" << target.name << "' has no sources; skipping\n\n";

    return;
  }

  const auto eff = compute_effective(target);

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
    const auto src_path = source.path.generic_string();

    //
    // pick rule by extension. We default to cxx_compile because the project
    // already has its standard-flag baked into cflags_<target>; .c files
    // use the cc rule (so c_standard, when present, applies).
    //

    const bool is_c = source.path.has_extension() && source.path.extension() == ".c";

    const std::string obj_path =
      "$builddir/obj/" + target.name + "/" + src_path + ".o";

    stream << "build " << obj_path << ": " << (is_c ? "cc_compile" : "cxx_compile") << ' '
           << src_path << '\n';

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
  // aliases: emit a phony per alias so `ninja Foo::foo` resolves to the
  // real output. Ninja accepts `::` in target names.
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

auto NinjaBackend::emit(std::ostream& stream, const BackendGraph& graph) -> void
{
  stream << "# Generated by Melon " << MELON_VERSION_STRING << "\n";

  stream << "# Backend: ninja\n";

  stream << "# Project: " << graph.project_name << "\n\n";

  emit_rules(stream);

  emit_skipped_directives(stream, graph);

  for (const auto* target : graph.targets)
  {
    if (target)
    {
      emit_target(stream, *target);
    }
  }
}

} // namespace Melon
