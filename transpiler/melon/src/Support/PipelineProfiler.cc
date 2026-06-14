#include <Melon/Support/PipelineProfiler.hpp>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <ostream>
#include <sstream>
#include <string>
#include <utility>

#if defined(__linux__) || defined(__APPLE__)
#  include <sys/resource.h>
#  include <sys/time.h>
#endif

namespace Melon
{

namespace
{

//
// format a duration as a compact human-readable string with adaptive units
// (ns / μs / ms / s). always two-decimal precision so the column stays a
// stable width in the report table.
//
auto format_duration(std::chrono::microseconds value) -> std::string
{
  const auto micros = static_cast<double>(value.count());

  std::ostringstream stream;

  stream << std::fixed << std::setprecision(2);

  if (micros < 1.0)
  {
    stream << (micros * 1000.0) << " ns";
    return stream.str();
  }

  if (micros < 1000.0)
  {
    stream << micros << " us";
    return stream.str();
  }

  if (micros < 1'000'000.0)
  {
    stream << (micros / 1000.0) << " ms";
    return stream.str();
  }

  stream << (micros / 1'000'000.0) << " s";

  return stream.str();
}

//
// format a byte count with adaptive units (B / KB / MB). signed input so
// negative deltas (page reclaim) render as e.g. "-12 KB".
//
auto format_bytes(std::int64_t bytes) -> std::string
{
  const auto         absolute = std::abs(bytes);
  const char*        sign     = bytes < 0 ? "-" : "";
  std::ostringstream stream;

  stream << std::fixed << std::setprecision(2);

  if (absolute < 1024)
  {
    stream << sign << absolute << " B";
    return stream.str();
  }

  if (absolute < 1024 * 1024)
  {
    stream << sign << (static_cast<double>(absolute) / 1024.0) << " KB";
    return stream.str();
  }

  stream << sign << (static_cast<double>(absolute) / (1024.0 * 1024.0)) << " MB";

  return stream.str();
}

auto format_bytes_unsigned(std::size_t bytes) -> std::string
{
  return format_bytes(static_cast<std::int64_t>(bytes));
}

//
// pad a string with trailing spaces so the column has a fixed visible width.
//
auto pad_right(const std::string& text, std::size_t width) -> std::string
{
  if (text.size() >= width)
  {
    return text;
  }

  return text + std::string(width - text.size(), ' ');
}

} // namespace

auto PipelineProfiler::current_rss_bytes() -> std::size_t
{
#if defined(__linux__)
  //
  // /proc/self/status: VmRSS is the current resident set size in kB.
  //
  std::ifstream status("/proc/self/status");

  if (!status.is_open())
  {
    return 0;
  }

  std::string line;

  while (std::getline(status, line))
  {
    if (line.starts_with("VmRSS:"))
    {
      std::size_t value = 0;

      for (char c : line)
      {
        if (c >= '0' && c <= '9')
        {
          value = value * 10 + static_cast<std::size_t>(c - '0');
        }
        else if (value != 0)
        {
          break;
        }
      }

      return value * 1024;
    }
  }
#endif

  return 0;
}

auto PipelineProfiler::peak_rss_bytes() -> std::size_t
{
#if defined(__linux__) || defined(__APPLE__)
  struct rusage usage{};

  if (getrusage(RUSAGE_SELF, &usage) != 0)
  {
    return 0;
  }

#  if defined(__APPLE__)
  //
  // mach reports ru_maxrss in bytes; linux reports it in kilobytes.
  //
  return static_cast<std::size_t>(usage.ru_maxrss);
#  else
  return static_cast<std::size_t>(usage.ru_maxrss) * 1024;
#  endif
#else
  return 0;
#endif
}

auto PipelineProfiler::instance() -> PipelineProfiler&
{
  static PipelineProfiler profiler;
  return profiler;
}

auto PipelineProfiler::enable() -> void { m_enabled = true; }

auto PipelineProfiler::disable() -> void { m_enabled = false; }

auto PipelineProfiler::enabled() const -> bool { return m_enabled; }

auto PipelineProfiler::reset() -> void { m_stages.clear(); }

auto PipelineProfiler::scope(std::string name) -> Scope
{
  return {*this, std::move(name)};
}

auto PipelineProfiler::stages() const -> const std::vector<PipelineStageReport>&
{
  return m_stages;
}

auto PipelineProfiler::record(PipelineStageReport report) -> void
{
  m_stages.push_back(std::move(report));
}

PipelineProfiler::Scope::Scope(PipelineProfiler& profiler, std::string name)

    : m_profiler(&profiler), m_name(std::move(name)), m_active(profiler.enabled())
{
  if (!m_active)
  {
    return;
  }

  m_start_rss = PipelineProfiler::current_rss_bytes();

  m_start = std::chrono::steady_clock::now();
}

PipelineProfiler::Scope::~Scope()
{
  if (!m_active || m_profiler == nullptr)
  {
    return;
  }

  const auto end       = std::chrono::steady_clock::now();
  const auto end_rss   = PipelineProfiler::current_rss_bytes();
  const auto peak      = PipelineProfiler::peak_rss_bytes();
  const auto duration  = std::chrono::duration_cast<std::chrono::microseconds>(end - m_start);
  const auto delta_raw = static_cast<std::int64_t>(end_rss) - static_cast<std::int64_t>(m_start_rss);

  PipelineStageReport entry{
    .name               = std::move(m_name),
    .duration           = duration,
    .memory_delta_bytes = delta_raw,
    .peak_rss_bytes     = peak,
  };

  m_profiler->record(std::move(entry));
}

auto PipelineProfiler::report(std::ostream& stream, bool colorize) const -> void
{
  if (m_stages.empty())
  {
    return;
  }

  const char* dim   = colorize ? "\x1b[2m"  : "";
  const char* bold  = colorize ? "\x1b[1m"  : "";
  const char* reset = colorize ? "\x1b[0m"  : "";
  const char* cyan  = colorize ? "\x1b[36m" : "";

  //
  // determine the maximum name width so the table stays aligned even
  // when stage names get long (e.g. graph-validation).
  //
  std::size_t name_width = std::string("Stage").size();

  for (const auto& stage : m_stages)
  {
    name_width = std::max(name_width, stage.name.size());
  }

  constexpr std::size_t time_width = 14;
  constexpr std::size_t delta_width = 14;
  constexpr std::size_t peak_width  = 14;

  std::chrono::microseconds total_duration{0};

  std::int64_t total_delta = 0;

  std::size_t final_peak = 0;

  for (const auto& stage : m_stages)
  {
    total_duration += stage.duration;
    total_delta    += stage.memory_delta_bytes;
    final_peak      = std::max(final_peak, stage.peak_rss_bytes);
  }

  stream << '\n';

  stream << cyan << bold << "== Pipeline Profile ==" << reset << '\n';

  stream << bold << pad_right("Stage", name_width + 2) << pad_right("Time", time_width)
         << pad_right("Mem Delta", delta_width) << pad_right("Peak RSS", peak_width) << reset << '\n';

  stream << dim << std::string(name_width + 2 + time_width + delta_width + peak_width, '-') << reset
         << '\n';

  for (const auto& stage : m_stages)
  {
    stream << pad_right(stage.name, name_width + 2)
           << pad_right(format_duration(stage.duration), time_width)
           << pad_right(format_bytes(stage.memory_delta_bytes), delta_width)
           << pad_right(format_bytes_unsigned(stage.peak_rss_bytes), peak_width) << '\n';
  }

  stream << dim << std::string(name_width + 2 + time_width + delta_width + peak_width, '-') << reset
         << '\n';

  stream << bold << pad_right("Total", name_width + 2)
         << pad_right(format_duration(total_duration), time_width)
         << pad_right(format_bytes(total_delta), delta_width)
         << pad_right(format_bytes_unsigned(final_peak), peak_width) << reset << '\n';
}

} // namespace Melon
