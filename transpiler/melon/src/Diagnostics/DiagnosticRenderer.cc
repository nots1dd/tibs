#include <Melon/Diagnostics/DiagnosticRenderer.hpp>

#include <algorithm>
#include <iomanip>
#include <sstream>

#include <Melon/Diagnostics/ANSI.hpp>
#include <Melon/Diagnostics/TerminalSupport.hpp>

namespace Melon
{

static auto line_number_width(size_t line) -> size_t { return std::to_string(line).size(); }

static auto severity_string(DiagnosticSeverity severity) -> std::string
{
  switch (severity)
  {
    case DiagnosticSeverity::Note:
      return "note";

    case DiagnosticSeverity::Warning:
      return "warning";

    case DiagnosticSeverity::Error:
      return "error";

    case DiagnosticSeverity::Fatal:
      return "fatal";
  }

  return "unknown";
}

static auto severity_background(DiagnosticSeverity severity) -> const char*
{
  switch (severity)
  {
    case DiagnosticSeverity::Note:
      return ANSI::BgCyan;

    case DiagnosticSeverity::Warning:
      return ANSI::BgYellow;

    case DiagnosticSeverity::Error:
      return ANSI::BgRed;

    case DiagnosticSeverity::Fatal:
      return ANSI::BgRed;
  }

  return ANSI::BgWhite;
}

//
// foreground color for the underline marker and label message. Errors get the
// loud red treatment; warnings de-escalate to yellow so a wall of warnings
// (e.g. interpolation refs to CMake variables) does not visually outshout
// real errors above it in the same output stream.
//
static auto severity_primary_color(DiagnosticSeverity severity) -> const char*
{
  switch (severity)
  {
    case DiagnosticSeverity::Note:
      return ANSI::Cyan;

    case DiagnosticSeverity::Warning:
      return ANSI::Yellow;

    case DiagnosticSeverity::Error:
    case DiagnosticSeverity::Fatal:
      return ANSI::Red;
  }

  return ANSI::Red;
}

static auto primary_marker(bool unicode) -> const char* { return unicode ? "▲" : "^"; }

static auto secondary_marker(bool unicode) -> const char* { return unicode ? "─" : "-"; }

static auto vertical_bar(bool unicode) -> const char* { return unicode ? "│" : "|"; }

static auto location_arrow(bool unicode) -> const char* { return unicode ? "╭─▶" : "-->"; }

static auto help_arrow(bool unicode) -> const char* { return unicode ? "╰─" : "`-"; }

//
// expands tabs into spaces for stable caret alignment
//

static auto expand_tabs(const std::string& line) -> std::string
{
  std::string result;

  for (char c : line)
  {
    if (c == '\t')
    {
      result += "    ";
    }
    else
    {
      result += c;
    }
  }

  return result;
}

//
// unified gutter prefix:
//
//   "   │ "
//   " 24 │ "
//

static auto gutter_prefix(size_t width, const char* gutter) -> std::string
{
  std::ostringstream stream;

  stream << ' ' << std::setw(static_cast<int>(width)) << "" << ' ' << gutter << ' ';

  return stream.str();
}

static void render_label(std::ostream& stream, const DiagnosticLabel& label,
                         DiagnosticSeverity severity, const SourceManager& source_manager,
                         bool use_color, bool use_unicode, size_t gutter_width)
{
  const auto& begin = label.span.begin;
  const auto& end   = label.span.end;

  const bool primary = label.style == DiagnosticLabelStyle::Primary;

  const char* color = primary ? severity_primary_color(severity) : ANSI::Cyan;

  const char* marker = primary ? primary_marker(use_unicode) : secondary_marker(use_unicode);

  const char* gutter = vertical_bar(use_unicode);

  if (use_color)
  {
    stream << ANSI::BrightBlack;
  }

  stream << ' ' << std::setw(static_cast<int>(gutter_width)) << begin.line << ' ' << gutter << ' ';

  if (use_color)
  {
    stream << ANSI::Reset;
  }

  stream << expand_tabs(source_manager.line(begin.line)) << '\n';

  if (use_color)
  {
    stream << ANSI::BrightBlack;
  }

  stream << gutter_prefix(gutter_width, gutter);

  if (use_color)
  {
    stream << ANSI::Reset;
  }

  for (size_t i = 1; i < begin.column; ++i)
  {
    stream << ' ';
  }

  const size_t underline_length =
    std::max<size_t>(1, end.column > begin.column ? end.column - begin.column : 1);

  if (use_color)
  {
    stream << color;
  }

  for (size_t i = 0; i < underline_length; ++i)
  {
    stream << marker;
  }

  //
  // label message
  //

  if (!label.message.empty())
  {
    stream << ' ' << label.message;
  }

  if (use_color)
  {
    stream << ANSI::Reset;
  }

  stream << '\n';
}

void DiagnosticRenderer::render(std::ostream& stream, const Diagnostic& diagnostic,
                                const SourceManager&           source_manager,
                                const DiagnosticRenderOptions& options)
{
  const bool use_color = options.color && terminal_supports_color();

  const bool use_unicode = options.unicode && terminal_supports_unicode();

  //
  // compute shared gutter width
  //

  size_t gutter_width = 1;

  for (const auto& label : diagnostic.labels)
  {
    gutter_width = std::max(gutter_width, line_number_width(label.span.begin.line));
  }

  const char* gutter = vertical_bar(use_unicode);

  if (use_color)
  {
    stream << severity_background(diagnostic.severity) << ANSI::White << ANSI::Bold << ' '
           << severity_string(diagnostic.severity) << ' ' << ANSI::Reset;
  }
  else
  {
    stream << severity_string(diagnostic.severity);
  }

  if (options.show_error_codes)
  {
    const auto info = diagnostic_code_info(diagnostic.code);

    stream << ' ';

    if (use_color)
    {
      stream << ANSI::BrightBlack << ANSI::Bold;
    }

    stream << '[' << info.code << ']';

    if (use_color)
    {
      stream << ANSI::Reset;
    }
  }

  stream << ' ' << diagnostic.message << '\n';

  if (!diagnostic.labels.empty())
  {
    const auto& first = diagnostic.labels.front();

    if (use_color)
    {
      stream << ANSI::BrightBlack;
    }

    stream << gutter_prefix(gutter_width, "");

    stream << location_arrow(use_unicode) << ' ' << source_manager.filename() << ':'
           << first.span.begin.line << ':' << first.span.begin.column;

    if (use_color)
    {
      stream << ANSI::Reset;
    }

    stream << '\n';
  }

  if (use_color)
  {
    stream << ANSI::BrightBlack;
  }

  stream << gutter_prefix(gutter_width, gutter);

  if (use_color)
  {
    stream << ANSI::Reset;
  }

  stream << '\n';

  for (const auto& label : diagnostic.labels)
  {
    render_label(stream, label, diagnostic.severity, source_manager, use_color, use_unicode,
                 gutter_width);
  }

  for (const auto& note : diagnostic.notes)
  {
    if (use_color)
    {
      stream << ANSI::BrightBlack;
    }

    stream << gutter_prefix(gutter_width, gutter);

    if (use_color)
    {
      stream << ANSI::Reset;
    }

    if (use_color)
    {
      stream << ANSI::Cyan << ANSI::Bold;
    }

    stream << "note";

    if (use_color)
    {
      stream << ANSI::Reset;
    }

    stream << ": " << note.message << '\n';
  }

  if (diagnostic.help)
  {
    if (use_color)
    {
      stream << ANSI::BrightBlack;
    }

    stream << ' ' << std::string(gutter_width, ' ') << ' ';

    if (use_color)
    {
      stream << ANSI::Reset;
    }

    if (use_color)
    {
      stream << ANSI::Green << ANSI::Bold;
    }

    stream << help_arrow(use_unicode) << ' ' << "help";

    if (use_color)
    {
      stream << ANSI::Reset;
    }

    stream << ": " << *diagnostic.help << '\n';
  }

  if (options.show_fixits && !diagnostic.fixits.empty())
  {
    stream << '\n';

    for (const auto& fixit : diagnostic.fixits)
    {
      if (use_color)
      {
        stream << ANSI::BrightBlack;
      }

      stream << gutter_prefix(gutter_width, gutter);

      if (use_color)
      {
        stream << ANSI::Reset;
      }

      if (use_color)
      {
        stream << ANSI::Green << ANSI::Bold;
      }

      stream << "suggestion";

      if (use_color)
      {
        stream << ANSI::Reset;
      }

      stream << ": ";

      if (use_color)
      {
        stream << ANSI::White << ANSI::Bold;
      }

      stream << "insert '" << fixit.replacement << '\'';

      if (use_color)
      {
        stream << ANSI::Reset;
      }

      stream << '\n';
    }
  }
}

} // namespace Melon
