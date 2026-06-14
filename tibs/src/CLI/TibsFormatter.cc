#include <Tibs/CLI/TibsFormatter.hpp>

#include <sstream>
#include <string>

#include <Melon/Diagnostics/ANSI.hpp>

#include <Tibs/About.hpp>

namespace Tibs
{

namespace
{

//
// Resolve a palette against the formatter's colour/unicode toggles. Kept as a
// small struct so make_*_help reads the same as melon's CliFormatter.
//
struct Palette
{
  const char* reset;
  const char* bold;
  const char* dim;
  const char* cyan;
  const char* green;
  const char* white;
  const char* bright_black;
  const char* bg_green;
  const char* bg_yellow;
  const char* bg_magenta;
  const char* bg_cyan;
  const char* header_bar;
  const char* sub_bar;
  const char* arrow;
  const char* diamond;
};

auto palette(bool color, bool unicode) -> Palette
{
  using namespace Melon;

  const auto pick = [color](const char* code) { return color ? code : ""; };

  return Palette{
    .reset        = pick(ANSI::Reset),
    .bold         = pick(ANSI::Bold),
    .dim          = pick(ANSI::Dim),
    .cyan         = pick(ANSI::Cyan),
    .green        = pick(ANSI::Green),
    .white        = pick(ANSI::White),
    .bright_black = pick(ANSI::BrightBlack),
    .bg_green     = pick(ANSI::BgGreen),
    .bg_yellow    = pick(ANSI::BgYellow),
    .bg_magenta   = pick(ANSI::BgMagenta),
    .bg_cyan      = pick(ANSI::BgCyan),
    .header_bar   = unicode ? "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
                            : "============================================================",
    .sub_bar      = unicode ? "──────────────────────────────────────────────────────────────"
                            : "------------------------------------------------------------",
    .arrow        = unicode ? "▶" : ">",
    .diamond      = unicode ? "◆" : "*",
  };
}

auto section(const Palette& p, const std::string& title, const char* bg) -> std::string
{
  std::ostringstream stream;
  stream << bg << p.white << p.bold << ' ' << title << ' ' << p.reset;
  return stream.str();
}

auto accent(const Palette& p, const std::string& text, const char* fg) -> std::string
{
  std::ostringstream stream;
  stream << fg << p.bold << text << p.reset;
  return stream.str();
}

auto write_banner(std::ostringstream& stream, const Palette& p) -> void
{
  stream << p.cyan << p.bold << p.header_bar << p.reset << "\n\n";

  stream << "  " << p.bg_cyan << p.white << p.bold << " TIBS " << p.reset << "  " << p.dim
         << About::version_line() << p.reset << "\n\n";

  const std::string description{About::kProjectDescription};
  std::size_t       start = 0;

  while (start <= description.size())
  {
    const std::size_t end = description.find('\n', start);
    const std::string line =
      description.substr(start, end == std::string::npos ? std::string::npos : end - start);

    stream << p.dim << "  " << line << p.reset << '\n';

    if (end == std::string::npos)
    {
      break;
    }

    start = end + 1;
  }

  stream << '\n' << p.cyan << p.header_bar << p.reset << "\n\n";
}

} // namespace

auto TibsFormatter::is_root_app(const CLI::App* app) -> bool { return app->get_parent() == nullptr; }

auto TibsFormatter::make_root_help(const CLI::App* app, std::string name,
                                   CLI::AppFormatMode mode) const -> std::string
{
  const auto          p = palette(m_color, m_unicode);
  std::ostringstream  stream;

  if (m_show_banner)
  {
    write_banner(stream, p);
  }

  stream << section(p, "USAGE", p.bg_magenta) << "\n\n";
  stream << "  " << accent(p, "tibs", p.green) << " <command> [options]\n\n";

  if (!app->get_subcommands({}).empty())
  {
    stream << section(p, "COMMANDS", p.bg_green) << "\n\n";
    stream << make_subcommands(app, mode) << '\n';
  }

  stream << section(p, "OPTIONS", p.bg_yellow) << "\n\n";
  stream << make_groups(app, mode) << '\n';

  stream << section(p, "EXAMPLES", p.bg_cyan) << "\n\n";

  const auto example = [&](const char* text)
  { stream << "  " << p.bright_black << p.arrow << p.reset << ' ' << text << '\n'; };

  example("tibs new hello");
  example("tibs add fmt --git https://github.com/fmtlib/fmt --tag 10.2.1 --link fmt::fmt");
  example("tibs build");
  example("tibs run -- --flag value");
  example("tibs tree");
  example("tibs melon backend build.melon   # the melon transpiler, as a subcommand");

  stream << '\n' << p.bright_black << p.sub_bar << p.reset << '\n';
  stream << p.dim << "  " << p.diamond << ' ' << About::kProjectURL << '\n' << p.reset;

  return stream.str();
}

auto TibsFormatter::make_subcommand_help(const CLI::App* app, std::string name,
                                         CLI::AppFormatMode mode) const -> std::string
{
  const auto         p = palette(m_color, m_unicode);
  std::ostringstream stream;

  stream << "  " << p.bg_green << p.white << p.bold << ' ' << app->get_name() << " COMMAND "
         << p.reset << "\n\n";

  if (!app->get_description().empty())
  {
    stream << p.dim << "  " << app->get_description() << '\n' << p.reset << '\n';
  }

  stream << section(p, "USAGE", p.bg_magenta) << "\n\n";
  stream << make_usage(app, name) << '\n';

  const std::string positionals = make_positionals(app);

  if (!positionals.empty())
  {
    stream << section(p, "ARGUMENTS", p.bg_green) << "\n\n";
    stream << positionals << '\n';
  }

  stream << section(p, "OPTIONS", p.bg_yellow) << "\n\n";
  stream << make_groups(app, mode) << '\n';

  stream << '\n' << p.bright_black << p.sub_bar << p.reset << '\n';

  return stream.str();
}

auto TibsFormatter::make_help(const CLI::App* app, std::string name, CLI::AppFormatMode mode) const
  -> std::string
{
  if (is_root_app(app))
  {
    return make_root_help(app, name, mode);
  }

  return make_subcommand_help(app, name, mode);
}

} // namespace Tibs
