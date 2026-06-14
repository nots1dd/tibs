#pragma once

#include <CLI/Formatter.hpp>

namespace Melon
{

class CLIFormatter final : public CLI::Formatter
{
public:
  CLIFormatter() = default;

  //
  // controls whether the colored project banner block prints above the help.
  // toggled by the global --no-banner flag for terminals that don't render
  // the ANSI box cleanly (and for terser scripted help output).
  //

  auto set_show_banner(bool show) -> void { m_show_banner = show; }

  //
  // full help renderer
  //

  auto make_help(const CLI::App* app, std::string name, CLI::AppFormatMode mode) const
    -> std::string override;

  //
  // usage section
  //

  auto make_usage(const CLI::App* app, std::string name) const -> std::string override;

  //
  // grouped options section
  //

  auto make_groups(const CLI::App* app, CLI::AppFormatMode mode) const -> std::string;

  //
  // subcommands section
  //

  auto make_subcommands(const CLI::App* app, CLI::AppFormatMode mode) const -> std::string override;

private:
  //
  // root/subcommand split
  //

  auto make_root_help(const CLI::App* app, std::string name, CLI::AppFormatMode mode) const
    -> std::string;

  auto make_subcommand_help(const CLI::App* app, std::string name, CLI::AppFormatMode mode) const
    -> std::string;

  //
  // helpers
  //

  static auto is_root_app(const CLI::App* app) -> bool;

  bool m_show_banner = true;
};

} // namespace Melon
