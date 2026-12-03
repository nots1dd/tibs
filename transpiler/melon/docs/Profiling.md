# Melon Profiling

This document describes how Melon measures its own pipeline performance today, and the surfaces a future maintainer can lean on if they need to extend it. It does NOT cover compiler-level profiling (Linux `perf`, sampling profilers, eBPF) — that is orthogonal and lives outside the binary.

## 1. What Profiling Captures Today

When the CLI is invoked with `--profile`, every pipeline stage produces one row in a post-run table:

```
== Pipeline Profile ==
Stage                Time          Mem Delta     Peak RSS
-------------------------------------------------------------
lex                  423.00 us     0 B           18.45 MB
parse                1.21 ms       16.00 KB      18.46 MB
sema                 5.84 ms       128.00 KB     18.59 MB
graph-lower          1.43 ms       32.00 KB      18.62 MB
graph-validate       2.17 ms       8.00 KB       18.63 MB
backend-lower        892.00 us     16.00 KB      18.64 MB
backend-validate     341.00 us     0 B           18.64 MB
-------------------------------------------------------------
Total                12.31 ms      200.00 KB     18.64 MB
```

Each row reports:

| Column | Meaning |
|---|---|
| **Stage** | Name passed to `PipelineProfiler::scope("name")` at the call site |
| **Time** | Wall-clock duration from scope construction to scope destruction, measured with `std::chrono::steady_clock`. Auto-scaled units: ns / us / ms / s. |
| **Mem Delta** | `current_rss_end - current_rss_start` for the stage. Can be negative (rendered with leading `-`) if the OS reclaimed pages mid-stage. |
| **Peak RSS** | High-water RSS observed by the OS up to the moment the stage ended. Monotonic across stages. |

The footer row aggregates: total wall-clock, summed deltas (which equals end-of-pipeline RSS minus start-of-pipeline RSS), and the maximum peak observed across all stages.

## 2. How It Works Internally

The whole feature is two files: `include/Melon/Support/PipelineProfiler.hpp` and `src/Support/PipelineProfiler.cc`. Total surface is ~250 lines.

### 2.1 The Singleton

```cpp
PipelineProfiler::instance()  // process-wide, lazily constructed
```

There is one profiler per process. The CLI flips it on in `CLIApplication::run` when `--profile` is passed; library code in `FrontendPipeline` calls `instance().scope(...)` unconditionally and the scope object internally short-circuits when the profiler is disabled.

### 2.2 The RAII Scope

```cpp
class PipelineProfiler::Scope {
  PipelineProfiler*                     m_profiler;
  std::string                           m_name;
  std::chrono::steady_clock::time_point m_start;
  std::size_t                           m_start_rss;
  bool                                  m_active;
};
```

Construction snapshots the start time and current RSS. Destruction snapshots the end time, end RSS, and peak RSS, computes the delta, and pushes a `PipelineStageReport` into the profiler's stage list. When `m_active` is false (profiler disabled) the destructor is a no-op — so the "always-call" pattern at the call site has zero cost in the common case.

The scope is non-copyable and non-movable. It is intended for the strict pattern:

```cpp
{
  auto _stage = PipelineProfiler::instance().scope("graph-lower");
  // ...work...
}  // scope destructor pushes the report here
```

### 2.3 RSS Reading

Linux (`current_rss_bytes`): reads `/proc/self/status` and parses `VmRSS:` for the current resident set size in kB. The parser is hand-rolled to avoid pulling in a regex dependency or allocating intermediate `string_view`s.

Linux + macOS (`peak_rss_bytes`): calls `getrusage(RUSAGE_SELF, &usage)` and reads `ru_maxrss`. Linux reports kilobytes, macOS reports bytes — the function normalises to bytes.

On every other platform both functions return 0. The report row still prints (showing `0 B`); the time column remains accurate.

### 2.4 Where Stages Are Marked

Every entry point in `FrontendPipeline` is wrapped:

| Stage name | Where in FrontendPipeline.cc |
|---|---|
| `lex` | `lex()` and inline inside `parse()` and `analyze_source()` |
| `parse` | `parse()` and inline inside `analyze_source()` |
| `sema` | `analyze()` |
| `graph-lower` | inside `graph()` |
| `graph-validate` | inside `graph()` |
| `backend-lower` | inside `backend()` |
| `backend-validate` | inside `backend()` |

Adding a new stage is a one-liner — see §3.1 below.

### 2.5 Report Rendering

`PipelineProfiler::report(std::ostream&, bool colorize)`:

1. Returns early if no stages have been recorded.
2. Computes a stable column width by walking every recorded stage name once and taking the max.
3. Auto-scales each duration via `format_duration` (ns / μs / ms / s).
4. Renders the header, separator, per-stage rows, separator, footer with totals.
5. ANSI escapes are gated on the `colorize` parameter (passed `!no_color` from the CLI, matching the diagnostic renderer's convention).

The format is deliberately fixed-width and line-oriented so the output can be piped into `awk`, diffed across runs, or grep-stripped to a single stage.

## 3. Extending Profiling

These are the natural extension points, ordered from cheapest to most invasive. Every entry calls out the file to touch and any contract a future maintainer should be aware of.

### 3.1 Adding a New Stage

Wrap any block with `PipelineProfiler::instance().scope("name")`. The scope auto-records on destruction. Convention: use kebab-case names; if a stage decomposes into sub-stages, use a `parent.child` form so a future filter UI can group them. Example for a hypothetical new `mid-end-optimisation` step:

```cpp
{
  auto _stage = PipelineProfiler::instance().scope("mid-end-optimisation");
  optimisation_manager.run(result);
}
```

### 3.2 Per-Pass Profiling Inside a Manager

The semantic/graph/backend managers currently record a single bucket for the whole manager (e.g. `graph-validate` covers four passes). To break that down, give each pass its own scope:

```cpp
// each semantic pass runs over every translation unit (root + subdir
// children), so the natural place is the pipeline's per-unit loop:
for (auto* unit : units) {
  auto _stage = PipelineProfiler::instance().scope("sema." + pass.name());
  pass.run(unit->unit);
}
```

Requires adding a `name()` method to the pass base class. The output table grows but stays readable — the auto-width column handles the longer names.

### 3.3 Including the Profile Result in Failure Reports

Today the profile is only printed at end-of-process and only when `--profile` is set. To attach it to a CI failure log without forcing the flag, the CLI could:

1. Always enable, but render only on `--profile` or on non-zero exit.
2. Drop the report to a sibling file (`<output>.profile`) when generating a backend file.

Both changes live entirely in `CLIApplication::run` — no profiler changes needed.

### 3.4 Machine-Readable Output

The `report()` method renders to a fixed text format. For tools that want to consume the profile (perf-regression CI, dashboards), add a parallel `report_json(std::ostream&)`:

```cpp
auto PipelineProfiler::report_json(std::ostream& stream) const -> void {
  stream << "{\"stages\":[";
  for (std::size_t i = 0; i < m_stages.size(); ++i) {
    if (i) stream << ",";
    stream << "{\"name\":\"" << m_stages[i].name << "\","
           << "\"duration_us\":" << m_stages[i].duration.count() << ","
           << "\"mem_delta\":" << m_stages[i].memory_delta_bytes << ","
           << "\"peak_rss\":" << m_stages[i].peak_rss_bytes << "}";
  }
  stream << "]}";
}
```

Wire a `--profile-json` CLI flag that calls this instead of `report()`. The `PipelineStageReport` struct is already public so an alternative formatter does not need access to internals.

### 3.5 Sub-Stage Tree (Flamegraph-Style)

The current model is flat: every scope contributes one row. A nested model — scope A starts, scope B starts inside A, B ends, A ends — is achievable by giving `Scope` a parent pointer threaded through a thread-local "current scope" pointer:

```cpp
class PipelineProfiler {
  thread_local Scope* m_current_scope = nullptr;
  // ...
};
```

Each scope captures `m_parent = m_current_scope` on construction and restores `m_current_scope = m_parent` on destruction. `PipelineStageReport` gains a `parent_index` field. The report renderer can then print an indented tree or emit a flamegraph-compatible folded-stack file (`flamegraph.pl` from Brendan Gregg's toolkit consumes those).

### 3.6 Multi-Run Aggregation

For perf-regression CI a single run is noisy. The natural shape is:

```bash
melon --profile-json backend project.melon -o build/ > run-001.json
melon --profile-json backend project.melon -o build/ > run-002.json
# ...
```

…and then an external script computes percentiles across runs. The profiler does not need to handle this internally; the JSON output (§3.4) is the entire contract.

### 3.7 Per-Statement Profiling

The current bucket sizes are stage-level (whole `sema` pass, whole `graph-lower` pass). For users investigating "why is parsing slow on THIS file", finer granularity would help — e.g. per-target lowering time. Add scopes inside `GraphLoweringPass::visit_target` and friends:

```cpp
void GraphLoweringPass::visit_target(TargetNode& node) {
  auto _stage = PipelineProfiler::instance().scope("graph-lower.target." +
                                                   std::string(node.name.view()));
  // ...
}
```

The string-building cost only happens when the profiler is enabled (the disabled check is inside `Scope`'s constructor), but it does happen for every target. For the common case (no profiling) we'd want a `scope_lazy(std::function<std::string()>)` variant that defers the formatting. Worth it only when there is a real use case.

### 3.8 Allocator-Aware Memory Tracking

The current `memory_delta_bytes` reads RSS, which is OS-level and noisy (it changes when the kernel decides to reclaim, not when we allocate). For an accurate "this pass allocated N bytes" number, override `operator new`/`operator delete` to track per-thread allocations, or plug in a sampling allocator like jemalloc with profiling enabled. Both are heavy; the RSS-based reading is good enough to spot the obvious leaks and gives a sanity check.

## 4. Limitations of the Current Design

Some things to note:

- **The profiler is not thread-safe.** Multiple threads calling `scope()` race on `m_stages`. Melon's pipeline is single-threaded, so this is fine today. If pipeline parallelism lands, wrap the singleton's `m_stages` push with a mutex or move to a per-thread vector + merge step.
- **The singleton survives across `reset()`.** Calling `reset()` clears `m_stages` but does not disable the profiler. This is intentional: long-running drivers that process multiple files can clear between files and keep recording.
- **RSS is process-wide.** A stage that allocates 50 MB and frees it before the stage ends will show `Mem Delta = 0 B` because the snapshot fires at scope destruction, after the free. For per-allocation accounting, see §3.8.
- **The profile prints to stderr** (via the CLI). Redirecting stdout to capture build output keeps the profile visible. Redirecting `2>&1 >file` will collide with diagnostic output.
- **The scope name is captured by value.** Computing `"graph-lower.target." + name` allocates a string even when profiling is disabled. For hot paths see §3.7's `scope_lazy` proposal.

## 5. Operational Notes

- **Comparing runs:** wall-clock times include system noise. Run any change at least 3× and look at the median, not the single sample.
- **Cold vs warm:** the lexer's first run touches files cold from disk; subsequent runs hit the OS page cache. `--profile`'s `lex` row for the first run can be 10× slower than the second on the same file.
- **The pipeline-profiler test** (`tests/Support/PipelineProfiler.cc`) is the regression guard for behaviour changes. If you change the report format or the scope semantics, that test catches the obvious breakage.
- **Disabling the profiler at compile time:** there is no preprocessor switch today. The runtime check inside `Scope`'s constructor already short-circuits to near-zero overhead, so compile-time elimination has not been worth the complexity. If memory-constrained embedded targets need it, an `#ifdef MELON_NO_PROFILER` around the `scope()` call sites is the smallest change.
