#pragma once

#include <array>
#include <cstddef>
#include <cstdlib>
#include <iostream>
#include <string>
#include <string_view>

#include <Melon/Diagnostics/ANSI.hpp>

namespace Tibs::Console
{

//
// tibs status output. Shares melon's ANSI palette and its Unicode/ASCII-
// fallback discipline so the two tools read as one toolchain. These helpers are
// for tibs' own progress/status lines; diagnostics that originate inside the
// melon pipeline are rendered by melon's DiagnosticReporter and keep their own
// styling.
//
// The visual model is a "rail": a build wraps its steps in a vertical rail
//
//     ┄┄ demo (debug) ┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄
//     │ ◆ Resolving    1 dependency
//     │ ◆ Compiling    demo
//     ╰ ✓ Finished     debug build in 0.05s
//
// opened with rail_open(), closed with rail_close(); interior steps use the
// ordinary status(). Standalone commands (Created/Added/…) call status() with
// no rail open and render without the rail prefix.
//
// Colour and Unicode are global toggles so the CLI's --no-color / --ascii flags
// (and the NO_COLOR env var) switch every consumer, including subprocess dimming
// in Process.
//

namespace detail
{
inline auto color_flag() -> bool&
{
  static bool enabled = std::getenv("NO_COLOR") == nullptr;

  return enabled;
}

inline auto unicode_flag() -> bool&
{
  static bool enabled = true;

  return enabled;
}

//
// Whether a rail is currently open: interior status() lines get the "│ " prefix
// until rail_close() draws the closing "╰ " corner.
//
inline auto rail_flag() -> bool&
{
  static bool open = false;

  return open;
}
} // namespace detail

inline auto set_enabled(bool enabled) -> void { detail::color_flag() = enabled; }

inline auto colors_enabled() -> bool { return detail::color_flag(); }

inline auto set_unicode(bool enabled) -> void { detail::unicode_flag() = enabled; }

inline auto unicode_enabled() -> bool { return detail::unicode_flag(); }

//
// The escape used to de-emphasise streamed subprocess output (cmake, ninja,
// git): melon's BrightBlack == dark gray. Empty when colour is off.
//
inline auto dim_code() -> const char* { return colors_enabled() ? Melon::ANSI::BrightBlack : ""; }

inline auto reset_code() -> const char* { return colors_enabled() ? Melon::ANSI::Reset : ""; }

//
// Glyphs, each with an ASCII fallback for --ascii / dumb terminals.
//
namespace glyph
{
inline auto bullet() -> const char* { return unicode_enabled() ? "◆" : "*"; }
inline auto check() -> const char* { return unicode_enabled() ? "✓" : "+"; }
inline auto arrow() -> const char* { return unicode_enabled() ? "▶" : ">"; }
inline auto download() -> const char* { return unicode_enabled() ? "↓" : "v"; }
inline auto cross() -> const char* { return unicode_enabled() ? "✗" : "x"; }
inline auto warn() -> const char* { return unicode_enabled() ? "⚠" : "!"; }
inline auto info() -> const char* { return unicode_enabled() ? "ℹ" : "i"; }

inline auto rail_bar() -> const char* { return unicode_enabled() ? "│" : "|"; }
inline auto rail_corner() -> const char* { return unicode_enabled() ? "╰" : "\\"; }
inline auto rail_dash() -> const char* { return unicode_enabled() ? "┄" : "-"; }

//
// Spinner frame for index `i` — a braille wheel under Unicode, an ASCII
// fallback otherwise. Used by the animated fetch progress indicator.
//
inline auto spinner(std::size_t i) -> const char*
{
  if (unicode_enabled())
  {
    static constexpr std::array<const char*, 10> frames{"⠋", "⠙", "⠹", "⠸", "⠼",
                                                        "⠴", "⠦", "⠧", "⠇", "⠏"};
    return frames[i % frames.size()];
  }

  static constexpr std::array<const char*, 4> frames{"|", "/", "-", "\\"};
  return frames[i % frames.size()];
}
} // namespace glyph

//
// Colour `text` with `code` (+ bold). A no-op when colour is disabled.
//
inline auto paint(const char* code, std::string_view text) -> std::string
{
  if (!colors_enabled())
  {
    return std::string(text);
  }

  return std::string(code) + std::string(Melon::ANSI::Bold) + std::string(text) +
         std::string(Melon::ANSI::Reset);
}

inline auto dim(std::string_view text) -> std::string
{
  if (!colors_enabled())
  {
    return std::string(text);
  }

  return std::string(Melon::ANSI::BrightBlack) + std::string(text) + std::string(Melon::ANSI::Reset);
}

namespace detail
{
constexpr std::size_t kVerbColumn = 12;

//
// Render one status line. `lead` is the rail prefix (e.g. "│ ", "╰ ") or empty
// for a standalone line; `glyph`/`accent` colour the marker and verb.
//
inline auto emit(std::string_view lead, const char* glyph, std::string_view verb,
                 std::string_view message, const char* accent) -> void
{
  const std::size_t width = std::string(verb).size();
  const std::size_t pad   = width < kVerbColumn ? kVerbColumn - width : 1;

  std::cerr << "  " << lead << paint(accent, glyph) << ' ' << paint(accent, verb)
            << std::string(pad, ' ') << message << '\n';
}
} // namespace detail

//
// Whether a build rail is currently open (interior lines get the "│ " prefix).
// Lets the animated fetch indicator match the rail's indentation.
//
inline auto rail_active() -> bool { return detail::rail_flag(); }

//
// The rail prefix for an interior line ("│ ") or empty when no rail is open.
//
inline auto rail_lead() -> std::string
{
  return detail::rail_flag() ? (dim(glyph::rail_bar()) + " ") : std::string{};
}

//
// Padding that aligns a message to the fixed verb column, matching status().
//
inline auto verb_pad(std::string_view verb) -> std::string
{
  const std::size_t width = verb.size();
  const std::size_t pad   = width < detail::kVerbColumn ? detail::kVerbColumn - width : 1;

  return std::string(pad, ' ');
}

//
// Status line: a coloured marker + bold verb (aligned to a fixed column) +
// detail. `accent` picks the colour (defaults to green, melon's primary
// accent); `marker` overrides the glyph (defaults to the bullet). Gains the
// rail prefix automatically while a rail is open.
//
inline auto status(std::string_view verb, std::string_view message,
                   const char* accent = Melon::ANSI::Green, const char* marker = nullptr) -> void
{
  const char*       g    = marker != nullptr ? marker : glyph::bullet();
  const std::string lead = detail::rail_flag() ? (dim(glyph::rail_bar()) + " ") : std::string{};

  detail::emit(lead, g, verb, message, accent);
}

//
// Open a build rail: a dashed header that visually groups the steps that
// follow until rail_close().
//
inline auto rail_open(std::string_view title) -> void
{
  std::string dashes;

  for (int i = 0; i < 22; ++i)
  {
    dashes += glyph::rail_dash();
  }

  std::cerr << "  " << dim(std::string(glyph::rail_dash()) + glyph::rail_dash() + " ")
            << paint(Melon::ANSI::Cyan, title) << ' ' << dim(dashes) << '\n';

  detail::rail_flag() = true;
}

//
// Close the rail on its final step, drawing the "╰" corner. Defaults to a green
// check marker (the "Finished" line).
//
inline auto rail_close(std::string_view verb, std::string_view message,
                       const char* accent = Melon::ANSI::Green, const char* marker = nullptr) -> void
{
  const char*       g    = marker != nullptr ? marker : glyph::check();
  const std::string lead = dim(glyph::rail_corner()) + " ";

  detail::emit(lead, g, verb, message, accent);

  detail::rail_flag() = false;
}

inline auto info(std::string_view message) -> void
{
  std::cerr << "  " << paint(Melon::ANSI::Cyan, glyph::info()) << ' ' << message << '\n';
}

inline auto warn(std::string_view message) -> void
{
  std::cerr << "  " << paint(Melon::ANSI::Yellow, glyph::warn()) << ' '
            << paint(Melon::ANSI::Yellow, "warning") << ": " << message << '\n';
}

inline auto error(std::string_view message) -> void
{
  std::cerr << "  " << paint(Melon::ANSI::Red, glyph::cross()) << ' '
            << paint(Melon::ANSI::Red, "error") << ": " << message << '\n';
}

} // namespace Tibs::Console
