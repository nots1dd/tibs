# Melon Backends

This document describes how Melon's backend layer is structured, how each backend declares which Melon constructs it supports, and how the validation/emission split keeps the "what is supported" question answerable in one place per backend. For the language surface this layer consumes, see `Language.md`. For the internal compilation pipeline that feeds it, see `Internals.md`.

## 1. Architectural Overview

The backend stage starts with a `BackendGraph` — a flat, post-resolution intermediate representation produced by `BackendLoweringPass`. Every backend consumes the same graph; what differs is what each backend can express. Three pass categories run for every backend invocation:

```
BackendGraph
  │
  ▼
BackendValidationPassManager     ←── backend-specific passes (this doc)
  │   one pass per backend; emits diagnostics, no output writing
  │
  ▼
Backend::emit(stream, graph)     ←── writes the output file
  │
  ▼
CLI Backend command renders diagnostics + writes the file
```

Three principles hold across every backend:

- **Validation is read-only**. Passes inspect the graph and push diagnostics. They never mutate the graph and never produce build output.
- **Emit assumes a validated graph**. By the time `emit()` runs, the validation pass for that backend has already flagged everything the backend cannot handle. Emit can skip those constructs (writing a comment in the output, or doing nothing) but does not need to re-discover them.
- **The CLI is the only consumer that runs both**. Tests that exercise just the validation pass or just the emit step can do so independently — both halves are pure functions of `BackendGraph`.

### 1.1 Backend-Agnostic Resolution

A handful of source-side conveniences (glob patterns, string interpolation, language standards) are resolved *before* any backend sees the graph, by passes that live in the graph layer rather than the backend layer. The result: every backend consumes an identical, already-expanded `BackendGraph`. Concretely:

| Source feature | Resolved by | Backends see |
|---|---|---|
| `sources [ "src/*.cc" ]` | `GlobExpansionPass` (`src/Graph/Passes/GlobExpansionPass.cc`) | A flat list of absolute file paths. No `file(GLOB)` in CMake output, no wildcard rules in Ninja. |
| `cpp_std 23` at project scope | `GraphLoweringPass::apply_project_defaults` | A per-target standard on every non-interface target that did not override it. |
| `${path}` interpolation in literals | `Evaluator` (`src/Eval/Evaluator.cc`) | The resolved text. Unresolved paths are hard errors before any backend runs. |
| `if` / `option` / `let` / `message` | `GraphLoweringPass` + `ConfigContext` | Nothing at all — the configure step evaluated them. Only taken branches survive. |
| `check has_header "x.h"` | `ProbeEngine` (`src/Eval/ProbeEngine.cc`) | A concrete boolean. |
| `dependency "x"` | `GraphLoweringPass` + `ProbeEngine` (pkg-config, git) | A resolved `ExternalDependency` with found/cflags/libs or a fetched source tree. |

This is the architectural point: every "what files does this target actually compile" question is answered once, in graph land, regardless of which backend will write the build file. Adding a Meson backend tomorrow inherits glob expansion for free.

## 2. The Subset Model

Every backend declares a **subset** of Melon that it is willing to translate. The configure step resolves options, conditions, interpolation, checks, and discovery before any backend runs, so the subsets are wide: CMakeBackend's subset is "everything", and NinjaBackend's subset is "everything except fetched dependencies that ship no `melon.build`". A construct that falls outside a backend's subset is handled in one of three ways:

| Disposition | When to use | Where the diagnostic comes from |
|---|---|---|
| **Reject** | Construct produces invalid output (e.g. invalid target name in CMake) | Validation pass emits an Error; pipeline halts before emit |
| **Skip** | Construct has no equivalent but the rest of the file still emits useful output | Validation pass emits a Warning; emit writes an inline `# skipped` comment but proceeds |
| **Translate** | Construct is in the subset | No diagnostic; emit handles it directly |

The split between Reject and Skip is the backend's call. Default to Skip when in doubt — the user has explicit knobs (`--Werror`, `--suppress B003`) to control how strict they want to be, and a Warning preserves the option of writing a partially-useful file. Rejection means the user gets nothing.

Two consequences of this model:

1. **Knowing what a backend supports is a one-file question.** Read the backend's validation pass. That source file is the authoritative list. No other file (not the emit, not this doc, not `Language.md`) gets to invent constraints that aren't in the validation pass.
2. **A backend's emit is allowed to assume the validation passed.** It does not need defensive checks for constructs the validation pass already rejected.

## 3. Pipeline Wiring

`FrontendPipeline::backend(result, backend_name)` is the entry point. The `backend_name` parameter selects which validation passes run:

```cpp
BackendValidationManager validation;

if (backend_name == "ninja") {
  validation.add_pass<NinjaValidationPass>();
} else {
  validation.add_pass<CMakeValidationPass>();  // default
}

validation.run(result.backend_graph);
```

Diagnostics from the validation pass are appended to `result.semantic_diagnostics`, so the CLI Backend command renders them through the same `DiagnosticReporter` path it uses for sema and graph diagnostics. The user's `--suppress` / `--Werror` / `--no-warnings` flags apply uniformly.

After validation, `Backend::emit(stream, graph)` runs. Backends may also produce a smaller stream of diagnostics through `backend.diagnostics()` (the base class has a default-empty vector) — used for emit-time issues that cannot be detected statically. NinjaBackend does not use this path: every check it can do, the validation pass already did.

## 4. Backend Catalogue

### 4.1 CMake (`--name cmake`, default)

Source: `src/Backend/Backends/CMakeBackend.cc`, validation: `src/Backend/Passes/CMakeValidationPass.cc`.

**Subset: full Melon.** CMake is itself a generator with full configure-time semantics, so every Melon construct maps to some CMake form. The emission rules are documented exhaustively in `Internals.md §6.3` (directives table, operator mapping, visibility groups) and `§6.4` (caveats: STREQUAL for `==`, no version comparison, aliases dropped on executables, etc.).

**CMakeValidationPass enforces:**

| Check | Diagnostic |
|---|---|
| Target name matches `^[A-Za-z_][A-Za-z0-9_-]*$` | `B004 InvalidBackendTargetName` (Error) |
| Non-interface target has at least one source file | `B002 InvalidBackendState` (Error) |

These are hard rejections — CMake would emit invalid syntax if we let them through. There are no Skip-class diagnostics; everything in the source maps to something CMake understands.

### 4.2 Ninja (`--name ninja`)

Source: `src/Backend/Backends/NinjaBackend.cc`, validation: `src/Backend/Passes/NinjaValidationPass.cc`.

**Subset: the whole resolved graph, minus foreign fetched dependencies.** The configure step hands Ninja a fully-baked graph — exact commands, exact inputs, exact outputs — which is precisely Ninja's native model. The old skip list (`option`, `let`, `message`, `if`/`else`, `raw`, `include`, `fetch_content`, `package`, conditional properties, `${...}`) is gone entirely.

**Inside the subset (translated):**

| Melon | Ninja emission |
|---|---|
| `executable`, `static_library`, `shared_library` | `build $builddir/<output>: link_exe \| link_static \| link_shared <objs>` |
| `interface` target | `build <name>: phony` (no inputs); usage requirements flow into consumers via the visibility walk |
| `sources` | One `build <obj>: cxx_compile <src>` per source. `.c` files use `cc_compile`. Generated sources compile from `$builddir/`. |
| `include_dirs`, `defines`, `compile_options`, `link_options` (with visibility) | per-target `includes_<t>` / `defines_<t>` / `cflags_<t>` / `libs_<t>` variables; PUBLIC/INTERFACE entries inherited by direct consumers |
| `deps` (Melon targets) | The dep's artifact becomes a link input |
| `deps` (external dependencies) | pkg-config `cflags`/`libs` baked into the consumer's compile/link lines |
| `deps` (raw strings) | `-l<name>` for bare names, `-l<Tail>` for `Ns::Tail`, verbatim for `-` flags and paths |
| `aliases` | `build <alias>: phony <output>` |
| `c_std` / `cpp_std` / `fortran_std` | Prepended to compile flags as `-std=c++N` / `-std=cN` |
| `pic` | `-fPIC` on the target's compiles |
| `output_name` | Renames the emitted artifact |
| `generate` | `rule generate_<name>` + `build $builddir/<outputs>: generate_<name> <inputs>` |
| `test` | `rule run_test` + `build test_<name>: run_test <exe>` + a `test` phony |
| `install` | `install_exec` / `install_file` rules + an `install` phony, driven by `prefix` (default `/usr/local`) |
| `raw ninja` | verbatim; other tags silently ignored |

**Outside the subset:**

| Melon | Why Ninja can't | What you see |
|---|---|---|
| `dependency { fetch }` where the fetched project ships no `melon.build` | Ninja cannot lower a CMake project's sources | `B003` warning; the dep is skipped |
| a required system dependency pkg-config cannot find | Ninja has no configure-time discovery of its own | `B005` error |

**Known limitations:**

- **One-hop visibility propagation only.** `compute_effective` walks each target's direct dependencies once and inherits their PUBLIC/INTERFACE entries. Deeper chains need the intermediate hop declared explicitly.
- **Heuristic linker mapping.** `deps [ "fmt::fmt" ]` becomes `-lfmt`. If the library is not on the linker's default search path, spell out a path-qualified entry instead.
- **Install rules are POSIX-flavored** (`install -Dm644/755`), matching the rest of the backend's shell assumptions.

## 5. Adding a New Backend

To add a backend (call it `Foo`):

1. **Decide the subset.** Audit `BuildDirectiveKind` and every field on `BackendTarget`. For each, classify as Translate / Skip / Reject. The result is a concrete list of inputs your validation and emission code needs to handle.

2. **Implement the validation pass.** Subclass `BackendValidationPass`, walk the `BackendGraph`, push a `B003 UnsupportedBackendFeature` Warning per Skip and a stricter code (e.g. a new `B005` or reuse `B001 UnsupportedBackendTarget`) per Reject. Make the pass strictly read-only.

3. **Implement the backend.** Subclass `Backend`, override `emit(stream, graph)`. Translate every construct in the Translate set. For Skip constructs, write a comment in the output if useful. Do not duplicate the validation pass's diagnostic emission — emit assumes validation passed.

4. **Register both.**
   - `available_backends()` in `src/CLI/Commands/Backend.cc` gains a `"foo"` entry.
   - `make_backend()` in the same file gains a branch returning `std::make_unique<FooBackend>()`.
   - `FrontendPipeline::backend(...)` gains an `if (backend_name == "foo") validation.add_pass<FooValidationPass>();` branch.

5. **Document the subset.** Add a §4.x section to this file mirroring the structure of §4.2. The table of "inside the subset" / "outside the subset" is the contract users rely on.

6. **Test both halves.** Tests for the validation pass should drive it directly (build a `BackendGraph` and call `pass.run(graph)`). Tests for emission should drive `backend.emit(stream, graph)` directly. The end-to-end test should go through `FrontendPipeline::backend_source(...)` with the new `--name`.

## 6. Diagnostic Codes for Backend Concerns

| Code | Severity (default) | Meaning |
|---|---|---|
| `B001 UnsupportedBackendTarget` | Error | Target kind cannot be produced by this backend (none currently rejected, but reserved) |
| `B002 InvalidBackendState` | Error | Internal — the lowered graph violates an invariant a backend depends on (e.g. non-interface target with no sources for CMake) |
| `B003 UnsupportedBackendFeature` | Warning | Construct lies outside the backend's subset; the backend drops it and continues. Today this fires only for fetched dependencies that ship no `melon.build` when targeting Ninja. |
| `B004 InvalidBackendTargetName` | Error | Target name violates backend-specific naming rules |
| `B005 DependencyUnavailable` | Error | A required dependency was not found at transpile time and this backend needs concrete flags for it (Ninja) |

## 7. The Inline Comment vs. the Diagnostic

The retired v1 language emitted `# skipped` comments into Ninja output for every unsupported construct; the current model has no such surface. The only inline comments a backend writes today are none at all — raw blocks for other backends are ignored silently by design, and the configure step eliminated every other skip category. Diagnostics remain the single reporting channel.
