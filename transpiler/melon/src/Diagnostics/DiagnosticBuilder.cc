#include <Melon/Diagnostics/DiagnosticBuilder.hpp>

namespace Melon
{

DiagnosticBuilder::DiagnosticBuilder(DiagnosticSeverity severity, DiagnosticCode code)
{
  m_diagnostic.severity = severity;

  m_diagnostic.code = std::move(code);

  const auto info = diagnostic_code_info(m_diagnostic.code);

  m_diagnostic.message = std::string(info.title);
}

auto DiagnosticBuilder::primary(SourceSpan span, std::string message) -> DiagnosticBuilder&
{
  m_diagnostic.labels.push_back(
    {.span = span, .style = DiagnosticLabelStyle::Primary, .message = std::move(message)});

  return *this;
}

auto DiagnosticBuilder::secondary(SourceSpan span, std::string message) -> DiagnosticBuilder&
{
  m_diagnostic.labels.push_back(
    {.span = span, .style = DiagnosticLabelStyle::Secondary, .message = std::move(message)});

  return *this;
}

auto DiagnosticBuilder::note(std::string message) -> DiagnosticBuilder&
{
  m_diagnostic.notes.push_back({.message = std::move(message)});

  return *this;
}

auto DiagnosticBuilder::help(std::string message) -> DiagnosticBuilder&
{
  m_diagnostic.help = std::move(message);

  return *this;
}

auto DiagnosticBuilder::fixit(SourceSpan span, std::string replacement) -> DiagnosticBuilder&
{
  m_diagnostic.fixits.push_back({.span = span, .replacement = std::move(replacement)});

  return *this;
}

auto DiagnosticBuilder::build() -> Diagnostic { return std::move(m_diagnostic); }

} // namespace Melon
