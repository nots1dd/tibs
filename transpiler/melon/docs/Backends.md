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
| `cpp_standard 23` at project scope | `GraphLoweringPass::lower_directive` | A `Variable` directive (`set(CMAKE_CXX_STANDARD 23)`) the CMake backend emits directly. Ninja flags it as B003 — `set` is configure-time. |
| `${name}` interpolation in literals | `GraphLoweringPass::expression_to_string` | A pre-stitched string containing literal `${name}` tokens that the *target* runtime expands (CMake at configure time, Ninja never — see Ninja caveats). |

This is the architectural point: every "what files does this target actually compile" question is answered once, in graph land, regardless of which backend will write the build file. Adding a Meson backend tomorrow inherits glob expansion for free.

## 2. The Subset Model

Every backend declares a **subset** of Melon that it is willing to translate. CMakeBackend's subset is "everything"; NinjaBackend's subset is "static compile/link only, no configure-time constructs". A construct that falls outside a backend's subset is handled in one of three ways:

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

**Subset: post-resolution build commands only.** Ninja is a build *executor*, not a generator. It expects a file with fully-baked commands, exact inputs, and exact outputs. Anything that needs a CMake configure pass — variables, options, find_package, generator expressions, configure-time conditionals — falls outside the subset.

**Inside the subset (translated):**

| Melon | Ninja emission |
|---|---|
| `executable`, `static_library`, `shared_library` | `build $builddir/<output>: link_exe \| link_static \| link_shared <objs>` |
| `interface` target | `build <name>: phony` (no inputs); usage requirements flow into consumers via the visibility walk |
| `sources` | One `build <obj>: cxx_compile <src>` per source. `.c` files use `cc_compile`. |
| `include_dirs` (with visibility) | `includes_<target> = -I<path> ...`. PUBLIC/INTERFACE entries inherited by direct consumers. |
| `defines` (with visibility) | `defines_<target> = -D<value> ...`. Same propagation. |
| `compile_options` (with visibility) | `cflags_<target> = -<flag> ...`. Same propagation. |
| `link` (raw library names) | `-l<name>` for bare names, `-l<Tail>` for `Ns::Tail` imported-target syntax, verbatim for entries starting with `-` or containing `/`. |
| `depends` (Melon-tracked targets) | Static archive of the dep is added as a link input. |
| `aliases` | `build <alias>: phony <output>` |
| `cpp_standard`, `c_standard`, `fortran_standard` | Prepended to compile flags as `-std=c++N` / `-std=cN` |

**Outside the subset (skipped with comment + B003 Warning):**

| Melon | Why Ninja can't | What you see |
|---|---|---|
| `option NAME = default "desc"` | CMake-configure-time variable; Ninja has no equivalent | `# skipped (no Ninja equivalent): option NAME` + B003 |
| `let NAME = expr` | Configure-time variable | `# skipped: let / standard NAME` + B003 |
| `message "..."` | Configure-time print | `# skipped: message` + B003 |
| `if`/`else` | Configure-time control flow | `# skipped: if/else (configure-time)` + B003 |
| `raw { ... }` (project or target scope) | Verbatim CMake syntax | `# skipped: raw block ...` + B003 |
| `include "path.cmake"` | Loads CMake code | `# skipped: include <path>` + B003 |
| `fetch_content NAME { ... }` | Requires a downloader and a generator | `# skipped: fetch_content NAME` + B003 |
| `package "NAME"` | Requires `find_package` resolution | `# skipped: package NAME` + B003 |
| String interpolation `${var}` | Holds for *Melon* variables passed through; for CMake-side variables defined in raw blocks, the unresolved `${name}` stays in the output and Ninja will not expand it | Currently no diagnostic; the unresolved name appears verbatim in the Ninja file |
| Conditional `TargetProperty` (compile_options/link/defines inside `if`) | Requires runtime conditional logic Ninja does not have | `# skipped: conditional target property on <target>` + B003 |
| Per-target `native_blocks` | Raw CMake on a target | `# skipped: raw block #N on target '<name>'` + B003 |

**Known limitations beyond the skip list:**

- **One-hop visibility propagation only.** `compute_effective` walks each target's direct dependencies once and inherits their PUBLIC/INTERFACE entries. Deeper chains (A depends on B depends on C; A wants C's PUBLIC entries) are not transitively chased. The mitigation is to declare the intermediate hop explicitly: have A depend on both B and C.
- **Heuristic linker mapping.** `link [ "fmt::fmt" ]` becomes `-lfmt` (namespace stripped). If the actual library is not on the linker's default search path, the build will fail. Use a path-qualified entry to be explicit: `link [ "/usr/local/lib/libfmt.a" ]`.
- **`${...}` interpolations pass through.** Names that resolve to a Melon `let` or `option` produce a Ninja-side `$name` reference (Ninja's variable syntax), but currently every `${var}` is emitted as-is. Ninja will not expand `${var}` — this is a gap and a future validation pass could flag it.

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
| `B002 InvalidBackendState` | Error | Internal — the lowered graph violates an invariant a backend depends on (e.g. dangling target pointer; non-interface target with no sources for CMake) |
| `B003 UnsupportedBackendFeature` | Warning | Construct lies outside the backend's subset; backend emits a comment and continues |
| `B004 InvalidBackendTargetName` | Error | Target name violates backend-specific naming rules |

`B003` is the most frequently emitted in practice — every Ninja invocation against a real Melon source produces at least one. The `--suppress B003` flag silences it project-wide for users who already know what their Ninja output is missing. `--Werror` turns every `B003` into an Error and aborts; useful in CI to enforce that a project's Melon source is ready to migrate to Ninja before flipping the default.

## 7. The Inline Comment vs. the Diagnostic

NinjaBackend writes a `# skipped (no Ninja equivalent): ...` comment in the output for every Skip-class construct, in addition to the validation-pass diagnostic. These serve different audiences:

- The **diagnostic** goes to the developer running `melon backend`. It includes the source span, a help line, and can be silenced with `--suppress`.
- The **comment** lives in the generated `build.ninja` file. It survives long after the developer has run melon — useful when someone is reading the build file directly (debugging a CI failure, auditing what flags actually got applied, etc.).

Both halves are produced from the same logical source-of-truth: NinjaValidationPass's enumeration of unsupported kinds. The comment writer in NinjaBackend mirrors that enumeration. Keeping the lists in sync is a manual concern at the moment; the tests in `tests/Backend/NinjaValidation.cc` and `tests/Backend/NinjaEmission.cc` exercise the same source through both paths, so a drift would surface there.
