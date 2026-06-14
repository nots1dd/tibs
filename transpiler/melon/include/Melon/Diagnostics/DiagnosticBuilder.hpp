#pragma once

#include <string>

#include <Melon/Diagnostics/Diagnostic.hpp>
#include <Melon/Diagnostics/ErrorCodes.hpp>

namespace Melon
{

class DiagnosticBuilder
{
public:
  DiagnosticBuilder(DiagnosticSeverity severity, DiagnosticCode code);

  auto primary(SourceSpan span, std::string message) -> DiagnosticBuilder&;

  auto secondary(SourceSpan span, std::string message) -> DiagnosticBuilder&;

  auto note(std::string message) -> DiagnosticBuilder&;

  auto help(std::string message) -> DiagnosticBuilder&;

  auto fixit(SourceSpan span, std::string replacement) -> DiagnosticBuilder&;

  auto build() -> Diagnostic;

private:
  Diagnostic m_diagnostic;
};

} // namespace Melon
