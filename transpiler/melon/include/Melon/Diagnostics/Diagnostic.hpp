#pragma once

#include <optional>
#include <string>
#include <vector>

#include <Melon/Diagnostics/ErrorCodes.hpp>
#include <Melon/Lexer/SourceSpan.hpp>

namespace Melon
{

enum class DiagnosticSeverity
{
  Note,
  Warning,
  Error,
  Fatal
};

enum class DiagnosticLabelStyle
{
  Primary,
  Secondary
};

struct DiagnosticLabel
{
  SourceSpan span;

  DiagnosticLabelStyle style = DiagnosticLabelStyle::Primary;

  std::string message;
};

struct DiagnosticNote
{
  std::string message;
};

struct DiagnosticFixIt
{
  SourceSpan span;

  std::string replacement;
};

struct Diagnostic
{
  DiagnosticSeverity severity = DiagnosticSeverity::Error;

  DiagnosticCode code;

  std::string message;

  std::vector<DiagnosticLabel> labels;

  std::vector<DiagnosticNote> notes;

  std::optional<std::string> help;

  std::vector<DiagnosticFixIt> fixits;
};

} // namespace Melon
