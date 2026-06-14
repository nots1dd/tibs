#pragma once

#include <CLI/Formatter.hpp>

namespace Tibs
{

class TibsFormatter final : public CLI::Formatter
{
public:
  TibsFormatter() = default;

  auto set_show_banner(bool show) -> void { m_show_banner = show; }

  auto set_color(bool color) -> void { m_color = color; }

  auto set_unicode(bool unicode) -> void { m_unicode = unicode; }

  auto make_help(const CLI::App* app, std::string name, CLI::AppFormatMode mode) const
    -> std::string override;

private:
  auto make_root_help(const CLI::App* app, std::string name, CLI::AppFormatMode mode) const
    -> std::string;

  auto make_subcommand_help(const CLI::App* app, std::string name, CLI::AppFormatMode mode) const
    -> std::string;

  static auto is_root_app(const CLI::App* app) -> bool;

  bool m_show_banner = true;
  bool m_color       = true;
  bool m_unicode     = true;
};

} // namespace Tibs
