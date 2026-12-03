#include <filesystem>

#include <Melon/Diagnostics/DiagnosticBuilder.hpp>
#include <Melon/Graph/Passes/FilesystemValidationPass.hpp>
#include <unordered_map>

namespace Melon
{

namespace
{

//
// paths carrying a CMake interpolation (`${var}`) cannot be validated at
// transpile time — the value is only known at configure time. Skip them so
// `include_dirs [ "${prefix}/include" ]` does not produce a misleading G005.
//

auto has_cmake_interpolation(const std::string& path) -> bool
{
  return path.find("${") != std::string::npos;
}

} // namespace

auto FilesystemValidationPass::run(BuildGraph& graph)

  -> void
{
  namespace fs = std::filesystem;

  for (auto* target : graph.targets)
  {
    //
    // duplicate source tracking
    //

    std::unordered_map<std::string, SourceSpan> seen_sources;

    //
    // source validation
    //

    for (const auto& source : target->sources)
    {
      const auto normalized = source.path.lexically_normal();

      const auto normalized_str = normalized.string();

      //
      // duplicate source
      //

      auto found = seen_sources.find(normalized_str);

      if (found != seen_sources.end())
      {
        m_diagnostics.push_back(
          DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::DuplicateSourceFile)
            .primary(source.span, "duplicate source file '" + normalized_str + "'")
            .secondary(found->second, "previous declaration here")
            .help("remove duplicated source entries")
            .build());

        continue;
      }

      seen_sources.emplace(normalized_str, source.span);

      if (has_cmake_interpolation(normalized_str))
      {
        continue;
      }

      //
      // generated sources are produced by a generate block at build time;
      // they cannot exist yet by definition.
      //

      if (source.generated)
      {
        continue;
      }

      //
      // missing source file
      //

      if (!fs::exists(normalized))
      {
        m_diagnostics.push_back(

          DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::MissingSourceFile)
            .primary(source.span, "source file '" + normalized_str + "' does not exist")
            .help("create the file or remove it from sources")
            .build());
      }
    }

    //
    // include directory validation
    //

    for (const auto& include : target->include_dirs)
    {
      const auto normalized     = include.path.lexically_normal();
      const auto normalized_str = normalized.string();

      if (has_cmake_interpolation(normalized_str))
      {
        continue;
      }

      if (!fs::exists(normalized) || !fs::is_directory(normalized))
      {
        m_diagnostics.push_back(
          DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::InvalidIncludeDirectory)
            .primary(include.span, "include directory '" + normalized_str + "' does not exist")
            .help("create the directory or remove it from include_dirs")
            .build());
      }
    }
  }

  //
  // install files must exist at transpile time.
  //

  for (const auto& install : graph.installs)
  {
    for (const auto& file : install.files)
    {
      auto path = fs::path(file);

      if (path.is_relative() && !install.root_dir.empty())
      {
        path = install.root_dir / path;
      }

      if (!fs::exists(path))
      {
        m_diagnostics.push_back(

          DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::MissingSourceFile)
            .primary(install.span, "install file '" + file + "' does not exist")
            .help("create the file or remove it from the install list")
            .build());
      }
    }
  }
}

} // namespace Melon
