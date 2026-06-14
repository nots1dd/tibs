#include <Melon/CLI/CLIFormatter.hpp>

#include <sstream>
#include <string>

#include <Melon/CLI/About.hpp>
#include <Melon/Diagnostics/ANSI.hpp>

namespace Melon
{

//
// styling config
//

static constexpr bool ENABLE_COLOR = true;

static constexpr bool ENABLE_UNICODE = true;

//
// ansi
//

static constexpr auto RESET = ENABLE_COLOR ? ANSI::Reset : "";

static constexpr auto BOLD = ENABLE_COLOR ? ANSI::Bold : "";

static constexpr auto DIM = ENABLE_COLOR ? ANSI::Dim : "";

static constexpr auto CYAN = ENABLE_COLOR ? ANSI::Cyan : "";

static constexpr auto GREEN = ENABLE_COLOR ? ANSI::Green : "";

static constexpr auto YELLOW = ENABLE_COLOR ? ANSI::Yellow : "";

static constexpr auto MAGENTA = ENABLE_COLOR ? ANSI::Magenta : "";

static constexpr auto WHITE = ENABLE_COLOR ? ANSI::White : "";

static constexpr auto BRIGHT_BLACK = ENABLE_COLOR ? ANSI::BrightBlack : "";

//
// backgrounds
//

static constexpr auto BG_CYAN = ENABLE_COLOR ? ANSI::BgCyan : "";

static constexpr auto BG_GREEN = ENABLE_COLOR ? ANSI::BgGreen : "";

static constexpr auto BG_YELLOW = ENABLE_COLOR ? ANSI::BgYellow : "";

static constexpr auto BG_MAGENTA = ENABLE_COLOR ? ANSI::BgMagenta : "";

//
// unicode
//

static constexpr auto HEADER_BAR =
  ENABLE_UNICODE ? "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
                 : "============================================================";

static constexpr auto SUB_BAR = ENABLE_UNICODE
                                  ? "──────────────────────────────────────────────────────────────"
                                  : "------------------------------------------------------------";

static constexpr auto ARROW = ENABLE_UNICODE ? "▶" : ">";

static constexpr auto DIAMOND = ENABLE_UNICODE ? "◆" : "*";

//
// helpers
//

static auto section(const std::string& title, const char* fg, const char* bg) -> std::string
{
  std::ostringstream stream;

  stream << bg << fg << BOLD << ' ' << title << ' ' << RESET;

  return stream.str();
}

static auto accent(const std::string& text, const char* fg) -> std::string
{
  std::ostringstream stream;

  stream << fg << BOLD << text << RESET;

  return stream.str();
}

//
// root detection
//

auto CLIFormatter::is_root_app(const CLI::App* app) -> bool { return app->get_parent() == nullptr; }

//
// usage
//

auto CLIFormatter::make_usage(const CLI::App* app, std::string name) const -> std::string
{
  return CLI::Formatter::make_usage(app, name);
}

//
// groups/options
//

auto CLIFormatter::make_groups(const CLI::App* app, CLI::AppFormatMode mode) const -> std::string
{
  return CLI::Formatter::make_groups(app, mode);
}

//
// subcommands
//

auto CLIFormatter::make_subcommands(const CLI::App* app, CLI::AppFormatMode mode) const
  -> std::string
{
  return CLI::Formatter::make_subcommands(app, mode);
}

//
// banner block shared between root and subcommand help
//

static auto write_banner(std::ostringstream& stream) -> void
{
  stream << CYAN << BOLD << HEADER_BAR << RESET << '\n' << '\n';

  stream << "  " << BG_CYAN << WHITE << BOLD << " MELON FRONTEND " << RESET
         << "  " << DIM << About::version_line() << RESET << '\n' << '\n';

  //
  // emit the project description line-by-line so each line gets the same
  // indent + DIM treatment regardless of how many \n the constant carries.
  //

  const std::string description{About::kProjectDescription};

  std::size_t start = 0;

  while (start <= description.size())
  {
    const std::size_t end = description.find('\n', start);

    const std::string line = description.substr(
      start, end == std::string::npos ? std::string::npos : end - start);

    stream << DIM << "  " << line << RESET << '\n';

    if (end == std::string::npos)
    {
      break;
    }

    start = end + 1;
  }

  stream << '\n' << CYAN << HEADER_BAR << RESET << "\n\n";
}

//
// root help
//

auto CLIFormatter::make_root_help(const CLI::App* app, std::string name,
                                  CLI::AppFormatMode mode) const -> std::string
{
  std::ostringstream stream;

  if (m_show_banner)
  {
    write_banner(stream);
  }

  //
  // usage
  //

  stream << section("USAGE", WHITE, BG_MAGENTA)

         << "\n\n";

  stream << "  " << accent("melon", GREEN) << " <command> [options]\n\n";

  //
  // commands. We use the filtered overload of get_subcommands rather than the
  // no-arg version because the latter only returns *parsed* subcommands - it
  // is always empty at help-render time, which is why earlier versions of
  // this help screen never printed a COMMANDS block.
  //

  if (!app->get_subcommands({}).empty())
  {
    stream << section("COMMANDS", WHITE, BG_GREEN)

           << "\n\n";

    stream << make_subcommands(app, mode)

           << '\n';
  }

  //
  // options
  //

  stream << section("OPTIONS", WHITE, BG_YELLOW)

         << "\n\n";

  stream << make_groups(app, mode)

         << '\n';

  //
  // examples
  //

  stream << section("EXAMPLES", WHITE, BG_CYAN)

         << "\n\n";

  stream << "  " << BRIGHT_BLACK << ARROW << RESET << " melon lex test.melon\n";

  stream << "  " << BRIGHT_BLACK << ARROW << RESET << " melon parse test.melon\n";

  stream << "  " << BRIGHT_BLACK << ARROW << RESET << " melon ast test.melon\n";

  stream << "  " << BRIGHT_BLACK << ARROW << RESET << " melon ast-json test.melon\n";

  stream << "  " << BRIGHT_BLACK << ARROW << RESET << " melon graph test.melon\n";

  stream << "  " << BRIGHT_BLACK << ARROW << RESET << " melon sema test.melon\n";

  //
  // footer
  //

  stream << '\n' << BRIGHT_BLACK << SUB_BAR << RESET << '\n';

  stream << DIM << "  " << DIAMOND << ' ' << About::kProjectURL << '\n' << RESET;

  stream << DIM << "  " << DIAMOND << " Melons are tasty :)\n" << RESET;

  return stream.str();
}

//
// subcommand help
//

auto CLIFormatter::make_subcommand_help(const CLI::App* app, std::string name,
                                        CLI::AppFormatMode mode) const -> std::string
{
  std::ostringstream stream;

  if (m_show_banner)
  {
    write_banner(stream);
  }

  stream << "  " << BG_GREEN << WHITE << BOLD << ' ' << app->get_name() << " COMMAND " << RESET
         << '\n'
         << '\n';

  if (!app->get_description().empty())
  {
    stream << DIM << "  " << app->get_description() << '\n' << RESET << '\n';
  }

  //
  // usage
  //

  stream << section("USAGE", WHITE, BG_MAGENTA)

         << "\n\n";

  stream << make_usage(app, name)

         << '\n';

  //
  // positional arguments (the inherited make_groups only renders option
  // groups, so positionals like `file` go through make_positionals)
  //

  const std::string positionals = make_positionals(app);

  if (!positionals.empty())
  {
    stream << section("ARGUMENTS", WHITE, BG_GREEN)

           << "\n\n";

    stream << positionals

           << '\n';
  }

  //
  // options
  //

  stream << section("OPTIONS", WHITE, BG_YELLOW)

         << "\n\n";

  stream << make_groups(app, mode)

         << '\n';

  //
  // examples
  //

  stream << section("EXAMPLES", WHITE, BG_CYAN)

         << "\n\n";

  stream << "  " << BRIGHT_BLACK << ARROW << RESET << " melon " << app->get_name()
         << " test.melon\n";

  //
  // footer
  //

  stream << '\n' << BRIGHT_BLACK << SUB_BAR << RESET << '\n';

  return stream.str();
}

//
// dispatcher
//

auto CLIFormatter::make_help(const CLI::App* app, std::string name, CLI::AppFormatMode mode) const
  -> std::string
{
  if (is_root_app(app))
  {
    return make_root_help(app, name, mode);
  }

  return make_subcommand_help(app, name, mode);
}

} // namespace Melon
