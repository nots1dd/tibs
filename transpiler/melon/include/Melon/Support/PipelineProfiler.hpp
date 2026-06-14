#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iosfwd>
#include <string>
#include <vector>

namespace Melon
{

//
// per-stage record captured by the profiler. memory values are bytes;
// peak_rss_bytes is the high-water RSS observed by the OS up to the end
// of the stage. memory_delta_bytes is end_rss - start_rss for the stage
// (can be negative if the OS reclaimed pages mid-stage, hence int64).
//
struct PipelineStageReport
{
  std::string               name;
  std::chrono::microseconds duration{0};
  std::int64_t              memory_delta_bytes = 0;
  std::size_t               peak_rss_bytes     = 0;
};

class PipelineProfiler
{
public:
  //
  // process-wide singleton. the CLI flips it on via --profile; library
  // code calls scope() unconditionally, which no-ops when disabled.
  //
  static auto instance() -> PipelineProfiler&;

  auto enable() -> void;

  auto disable() -> void;

  [[nodiscard]]
  auto enabled() const -> bool;

  auto reset() -> void;

  //
  // RAII guard that times the surrounding scope. when the profiler is
  // disabled the guard records nothing and the destructor is a no-op.
  //
  class Scope
  {
  public:
    Scope(PipelineProfiler& profiler, std::string name);

    Scope(const Scope&)                    = delete;
    auto operator=(const Scope&) -> Scope& = delete;

    Scope(Scope&&)                    = delete;
    auto operator=(Scope&&) -> Scope& = delete;

    ~Scope();

  private:
    PipelineProfiler*                              m_profiler;
    std::string                                    m_name;
    std::chrono::steady_clock::time_point          m_start;
    std::size_t                                    m_start_rss;
    bool                                           m_active;
  };

  [[nodiscard]]
  auto scope(std::string name) -> Scope;

  [[nodiscard]]
  auto stages() const -> const std::vector<PipelineStageReport>&;

  //
  // render the captured stages as a formatted table. no-op when empty.
  // colorize controls ANSI escapes; intended to mirror the diagnostic
  // renderer's `color` switch.
  //
  auto report(std::ostream& stream, bool colorize) const -> void;

  //
  // helpers for tests / external callers. read process RSS in bytes from
  // /proc/self/status (linux). returns 0 on unsupported platforms.
  //
  [[nodiscard]]
  static auto current_rss_bytes() -> std::size_t;

  [[nodiscard]]
  static auto peak_rss_bytes() -> std::size_t;

private:
  PipelineProfiler() = default;

  auto record(PipelineStageReport report) -> void;

  bool                             m_enabled = false;
  std::vector<PipelineStageReport> m_stages;
};

} // namespace Melon
