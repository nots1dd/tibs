#include <Melon/Backend/BackendTarget.hpp>

#include <Melon/Backend/Passes/CMakeValidationPass.hpp>

#include <Melon/Diagnostics/DiagnosticBuilder.hpp>

namespace Melon
{

auto CMakeValidationPass::run(BackendGraph& graph)

  -> void
{
  for (auto* target : graph.targets)
  {
    if (!target)
    {
      continue;
    }

    //
    // target name validation
    //

    if (!is_valid_target_name(target->name))
    {
      m_diagnostics.push_back(

        DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::InvalidBackendTargetName)
          .primary(target->span, "invalid CMake target name '" + target->name + "'")
          .help("target names must begin with a letter or underscore")
          .build());
    }

    //
    // empty source validation
    //

    if (target->sources.empty() && target->type != TargetType::Interface)
    {
      m_diagnostics.push_back(

        DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::InvalidBackendState)
          .primary(target->span, "target '" + target->name + "' has no source files")
          .help("add at least one source file")
          .build());
    }
  }
}

auto CMakeValidationPass::is_valid_target_name(const std::string& name) const

  -> bool
{
  return std::regex_match(name, m_name_regex);
}

} // namespace Melon
