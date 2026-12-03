#include <filesystem>

#include <Melon/Backend/BackendTarget.hpp>
#include <Melon/Backend/Passes/NinjaValidationPass.hpp>
#include <Melon/Diagnostics/DiagnosticBuilder.hpp>

namespace Melon
{

auto NinjaValidationPass::run(BackendGraph& graph) -> void
{
  for (const auto& dependency : graph.dependencies)
  {
    if (dependency.fetched)
    {
      //
      // a fetched project can fold into the Ninja graph only when it is
      // Melon-native (ships its own melon.build). CMake-based projects need
      // the CMake backend.
      //

      const auto melon_file = std::filesystem::path(dependency.source_dir) / "melon.build";

      if (dependency.found && !std::filesystem::exists(melon_file))
      {
        m_diagnostics.push_back(

          DiagnosticBuilder(DiagnosticSeverity::Warning, DiagnosticCode::UnsupportedBackendFeature)
            .primary(dependency.span,
                     "fetched dependency '" + dependency.package +
                       "' has no melon.build and cannot fold into the Ninja graph")
            .help("use the CMake backend (it emits add_subdirectory), or provide the "
                  "dependency's libraries via deps strings")
            .build());
      }

      continue;
    }

    if (dependency.required && !dependency.found)
    {
      m_diagnostics.push_back(

        DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::DependencyUnavailable)
          .primary(dependency.span,
                   "required dependency '" + dependency.package +
                     "' was not found by pkg-config")
          .help("the Ninja backend needs concrete flags at transpile time; install the package's "
                ".pc file or use the CMake backend")
          .build());
    }
  }
}

} // namespace Melon
