#include <Tibs/Project/Doctor.hpp>

#include <cstdlib>
#include <filesystem>
#include <initializer_list>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>

#include <unistd.h>

#include <Melon/CLI/About.hpp>
#include <Melon/Diagnostics/ANSI.hpp>

#include <Tibs/Console.hpp>
#include <Tibs/Package/Cache.hpp>
#include <Tibs/Package/CacheManager.hpp>
#include <Tibs/Process.hpp>

namespace Tibs::Project
{

namespace
{

namespace fs   = std::filesystem;
namespace ANSI = Melon::ANSI;

enum class Need
{
  Required,    // tibs cannot build without it
  Recommended, // strongly advised (speed / quality)
  Optional,    // nice to have / alternative
};

struct Report
{
  int errors   = 0;
  int warnings = 0;
};

auto is_executable(const fs::path& path) -> bool { return ::access(path.c_str(), X_OK) == 0; }

//
// PATH lookup, like `which`: the first executable, non-directory entry named
// `name` across $PATH.
//
auto which(const std::string& name) -> std::optional<fs::path>
{
  const char* path = std::getenv("PATH");

  if (path == nullptr)
  {
    return std::nullopt;
  }

  std::stringstream paths(path);
  std::string       dir;

  while (std::getline(paths, dir, ':'))
  {
    if (dir.empty())
    {
      continue;
    }

    const auto candidate = fs::path(dir) / name;

    std::error_code ec;
    if (fs::exists(candidate, ec) && !fs::is_directory(candidate, ec) && is_executable(candidate))
    {
      return candidate;
    }
  }

  return std::nullopt;
}

auto first_line(std::string text) -> std::string
{
  if (const auto newline = text.find('\n'); newline != std::string::npos)
  {
    text = text.substr(0, newline);
  }

  while (!text.empty() && (text.back() == '\r' || text.back() == ' '))
  {
    text.pop_back();
  }

  if (text.size() > 64)
  {
    text = text.substr(0, 61) + "...";
  }

  return text;
}

//
// Best-effort `<tool> --version`, first line. Empty when the tool does not
// support it; the caller then shows the resolved path instead.
//
auto version_of(const std::string& tool) -> std::string
{
  const auto result = Process::capture({tool, "--version"});

  return result.ok() ? first_line(result.output) : std::string{};
}

auto group(std::string_view title) -> void
{
  std::cout << '\n' << "  " << Console::paint(ANSI::Cyan, title) << '\n';
}

auto pad(std::string_view label) -> std::string
{
  constexpr std::size_t column = 16;

  return label.size() < column ? std::string(column - label.size(), ' ') : std::string(1, ' ');
}

auto tag(Need need) -> std::string
{
  switch (need)
  {
    case Need::Required:    return "required";
    case Need::Recommended: return "recommended";
    case Need::Optional:    return "optional";
  }

  return {};
}

//
// Emit a single result row and fold its outcome into the report counters.
//
auto emit(std::string_view label, bool found, const std::string& detail, Need need, Report& report)
  -> void
{
  std::cout << "    ";

  if (found)
  {
    std::cout << Console::paint(ANSI::Green, Console::glyph::check()) << ' ' << label << pad(label)
              << detail << '\n';
    return;
  }

  if (need == Need::Required)
  {
    ++report.errors;

    std::cout << Console::paint(ANSI::Red, Console::glyph::cross()) << ' ' << label << pad(label)
              << "not found  " << Console::dim("[required]") << '\n';
  }
  else if (need == Need::Recommended)
  {
    ++report.warnings;

    std::cout << Console::paint(ANSI::Yellow, Console::glyph::warn()) << ' ' << label << pad(label)
              << "not found  " << Console::dim("[recommended]") << '\n';
  }
  else
  {
    // Optional: muted, never a warning.
    std::cout << Console::dim(Console::glyph::bullet()) << ' ' << label << pad(label)
              << Console::dim("not found  [optional]") << '\n';
  }
}

//
// Check a single named tool (presence via PATH, version via --version).
//
auto check(std::string_view label, const std::string& tool, Need need, Report& report) -> void
{
  const auto found = which(tool);

  if (!found)
  {
    emit(label, false, {}, need, report);
    return;
  }

  const auto version = version_of(tool);
  emit(label, true, version.empty() ? found->string() : version, need, report);
}

//
// Check that *any* of `tools` is present (e.g. a C++ compiler, a fast linker),
// reporting whichever was found first.
//
auto check_any(std::string_view label, std::initializer_list<const char*> tools, Need need,
               Report& report) -> void
{
  for (const char* tool : tools)
  {
    if (const auto found = which(tool))
    {
      const auto version = version_of(tool);
      emit(label, true, version.empty() ? found->string() : version, need, report);
      return;
    }
  }

  emit(label, false, {}, need, report);
}

auto report_cache() -> void
{
  const auto root = Package::Cache::git_root();

  std::error_code ec;
  if (!fs::exists(root, ec))
  {
    std::cout << "    " << Console::dim(Console::glyph::bullet()) << " cache" << pad("cache")
              << Console::dim("empty (" + root.string() + ")") << '\n';
    return;
  }

  const auto entries = Package::CacheManager::entries();
  const auto size    = Package::CacheManager::human_size(Package::CacheManager::total_size());

  std::cout << "    " << Console::paint(ANSI::Green, Console::glyph::check()) << " cache"
            << pad("cache") << root.string() << "  "
            << Console::dim("(" + std::to_string(entries.size()) +
                            (entries.size() == 1 ? " package, " : " packages, ") + size + ")")
            << '\n';
}

} // namespace

auto Doctor::run() -> int
{
  Report report;

  std::cout << Console::paint(ANSI::Cyan, "tibs doctor") << "  "
            << Console::dim("environment & toolchain check") << '\n';

  group("Compiler toolchain");
  check_any("C compiler", {"cc", "gcc", "clang"}, Need::Required, report);
  check_any("C++ compiler", {"c++", "g++", "clang++"}, Need::Required, report);

  group("Build systems");
  check("cmake", "cmake", Need::Required, report);    // tibs generates CMake
  check("ninja", "ninja", Need::Required, report);    // tibs builds with -G Ninja
  check("make", "make", Need::Optional, report);
  check("meson", "meson", Need::Optional, report);

  group("Linkers");
  check("ld", "ld", Need::Required, report);
  check_any("fast linker", {"mold", "ld.lld", "lld", "ld.gold"}, Need::Recommended, report);

  group("Compile cache");
  check("ccache", "ccache", Need::Recommended, report);

  group("Code quality");
  check("clang-format", "clang-format", Need::Recommended, report); // tibs fmt
  check("clang-tidy", "clang-tidy", Need::Recommended, report);     // tibs lint

  group("Version control");
  check("git", "git", Need::Required, report); // git dependencies + scaffolding

  group("tibs");
  std::cout << "    " << Console::paint(ANSI::Green, Console::glyph::check()) << " melon"
            << pad("melon") << Console::dim("linked (" + Melon::About::version_line() + ")")
            << '\n';
  report_cache();

  std::cout << '\n' << "  ";

  if (report.errors > 0)
  {
    std::cout << Console::paint(ANSI::Red, std::to_string(report.errors) +
                                             (report.errors == 1 ? " error" : " errors"));
    if (report.warnings > 0)
    {
      std::cout << ", "
                << Console::paint(ANSI::Yellow, std::to_string(report.warnings) + " warning" +
                                                  (report.warnings == 1 ? "" : "s"));
    }
    std::cout << " — install the missing required tools before building.\n";
    return 1;
  }

  if (report.warnings > 0)
  {
    std::cout << Console::paint(ANSI::Yellow, std::to_string(report.warnings) +
                                               (report.warnings == 1 ? " warning" : " warnings"))
              << " — tibs will build, but some niceties are missing.\n";
    return 0;
  }

  std::cout << Console::paint(ANSI::Green, "all good") << " — your environment is ready.\n";
  return 0;
}

} // namespace Tibs::Project
