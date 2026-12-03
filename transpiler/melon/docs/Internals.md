# Melon Internals

This document describes how the Melon transpiler is implemented: the compilation pipeline, the intermediate representations it produces, and the rules the CMake backend follows when lowering them. For the user-facing language contract, see `Language.md`.

## 1. Pipeline Overview

A single invocation of `melon backend <file>` runs the following stages in order. Each stage is its own pass class; later stages consume only the output of earlier ones.

```
source text
  │
  ▼
Lexer ───────────► token stream
  │
  ▼
Parser ──────────► AST (TranslationUnit)
  │                  └─ subdir discovery: <dir>/melon.build files are parsed
  │                     recursively into FrontendResult.children, sharing the
  │                     root's ASTContext (interned names compare across files)
  ▼
Semantic analysis (runs over the root unit and every child unit)
    ├─ DeclarationPass         (global symbol table: targets, options, lets,
    │                           dependencies, generate blocks)
    ├─ BindingPass             (resolve identifiers, attributes, checks)
    └─ PropertyValidationPass  (scoped property registry, option typing)
  │
  ▼
GraphLoweringPass ────► BuildGraph (fully resolved)
  │                     THE CONFIGURE STEP: options, variables, conditions,
  │                     interpolation, feature checks (ProbeEngine), and
  │                     dependency probes/fetches evaluate in source order
  │                     against a ConfigContext. Only taken branches lower.
  ▼
GraphValidationManager
    ├─ GraphNormalizationPass  (paths re-root per declaring file; sort deps)
    ├─ GlobExpansionPass       (sources globs → concrete files)
    ├─ SelfDependencyPass      (G001)
    ├─ CycleDetectionPass      (G002)
    └─ FilesystemValidationPass (G003-G005, install files)
  │
  ▼
BackendLoweringPass ──► BackendGraph (backend-specific IR)
  │
  ▼
Backend validation → CMakeBackend / NinjaBackend .emit()
```

The earlier CLI subcommands (`lex`, `parse`, `ast`, `sema`, `graph`) stop the pipeline at the named stage and print the IR of that stage. Diagnostics from any stage halt the pipeline before the next stage runs.

The pipeline driver lives in `src/CLI/FrontendPipeline.cc`. Each stage caches its result on a `FrontendResult` so subsequent CLI calls can resume rather than re-run.

## 2. Lexer

Hand-written, single-pass, single-character lookahead (`peek(1)` for two-char operators). Source: `src/Lexer/Lexer.cc`.

- Keywords are recognized by tokenizing an identifier first, then looking it up in a static table.
- String escapes are validated inline; invalid escapes produce `L003` but parsing of the literal continues.
- Raw blocks are lexed as a single `RawBlock` token following a mandatory backend-tag identifier (`raw cmake { ... }`). The lexer counts brace depth so a raw block containing `{ }` survives intact. The token payload is the raw block's body, exclusive of the outer braces.
- `\$` keeps both bytes in the string lexeme so the parser's interpolation splitter can distinguish a literal `\${` from a real `${...}` interpolation.
- The lexer always emits a terminating `EndOfFile` token, simplifying parser bounds checks.

There is no fixup phase; tokens are immutable once produced. Diagnostics carry `SourceSpan`s tied directly to byte offsets in the source.

## 3. Parser

Recursive-descent, hand-written, panic-mode recovery. Source: `src/Parser/Parser.cc`.

Each `parse_*` method either returns a newly allocated AST node (owned by an `ASTContext`) or returns `nullptr` after emitting one or more diagnostics and synchronizing to a safe re-entry point. The `CHECK_FOR_PANIC()` macro at the top of each method ensures one diagnostic does not cascade.

### 3.1 Expression Grammar

Expressions use precedence climbing. The chain (lowest binding to highest) is:

```
parse_expression  → parse_logical_or
parse_logical_or  → parse_logical_and  ( (`||` | `or`)  parse_logical_and )*
parse_logical_and → parse_equality     ( (`&&` | `and`) parse_equality    )*
parse_equality    → parse_comparison   ( (`==` | `!=`)  parse_comparison  )*
parse_comparison  → parse_concat       ( (`<`|`>`|`<=`|`>=`) parse_concat   )*
parse_concat      → parse_unary        ( `+` parse_unary )*
parse_unary       → (`!` | `not`) parse_unary  |  parse_primary
parse_primary     → `(` parse_expression `)`
                 |  parse_array
                 |  parse_check_expression
                 |  parse_identifier_expression (plain or dotted attribute)
                 |  parse_literal
```

All operator nodes are left-associative. Parentheses are not preserved as AST nodes; precedence is captured by tree shape alone.

### 3.2 Memory Model

All nodes are allocated through `ASTContext::make<T>()`, which stores them in a `std::vector<std::unique_ptr<ASTNode>>`. Lifetimes are bulk-bound to the context, so a `TranslationUnit` is valid only while its `ASTContext` is alive. Tests and visitors must respect this.

## 4. Semantic Analysis

Implemented in `src/Sema/Passes/`. Each pass derives from `RecursiveASTVisitor` and contributes its own diagnostics vector. The pipeline runs each pass over the root unit and every subdir child unit (declarations hoist across all files before binding runs).

### 4.1 DeclarationPass

Inserts a `Symbol` into the global scope for every target, `option`, `let`, `dependency`, and `generate` declaration. Melon has no namespaces: every symbol is global, which is what makes cross-file references between subdir children work. Duplicate symbols emit `S001` (targets) or `S011`.

### 4.2 BindingPass

Walks every `IdentifierNode`, resolving it against the scope chain and storing the resolved `Symbol*` and `SymbolKind` on the node. Also validates the closed worlds of dotted attributes (`S016`, `host.*` / `compiler.*` / `project.*` / `<dep>.found` / `<gen>.outputs`) and check kinds (`S017`), and verifies a `test` block's `run` names a target (`S006`).

Unresolved identifiers are hard errors (`S002`) — there is no backend-variable passthrough. `nearest_string` (`src/Support/SuggestionEngine.cc`) surfaces "did you mean" hints. The `languages` property value is exempt from binding: its identifiers name toolchains, not symbols.

### 4.3 PropertyValidationPass

For each `PropertyNode`, looks the property name up in the `BuiltinProperties` registry (`src/Sema/BuiltinProperties.cc`), checks it is valid in the current scope (project vs target), then runs `TypeResolver` over the value and validates kind, array-ness, and visibility. On miss, emits `S003` with a typo suggestion. Failures emit `S004`–`S007`. The pass also enforces the file-structure rule (`S021`: root file holds exactly one project block, child files none), option default typing (`S012`/`S013`), interface-target `sources` rejection (`S018`), and per-element checks for the heterogeneous `deps` property.

`TypeResolver` (`src/Sema/TypeResolver.cc`) maps `ExpressionNode` to `ResolvedType`. Logical operators resolve to `Boolean`; `+` (concat) resolves to the operands' string/array type; identifiers bound to `let`/`option` declarations take the declared value's type; attributes take their known static type.

### 4.4 Symbol Table

`SymbolTable` (`src/Sema/SymbolTable.cc`) owns the root `Scope`. Each `Scope` is a `std::unordered_map<InternedString, Symbol>` with a parent pointer. Lookups walk the chain; `lookup_local` does not. Helper method `visible_names()` feeds the suggestion engine.

`SymbolKind` values: `Project`, `Target`, `Property`, `Variable`, `Dependency`, `Generate`. Both `let` and `option` declarations register as `Variable`-kind symbols; `dependency` and `generate` register their own kinds so `deps` and attribute reads can distinguish them.

## 5. Configure and Graph Lowering

`GraphLoweringPass` (`src/Sema/Passes/GraphLoweringPass.cc`) is the configure
step. It walks the units in source order and evaluates everything
transpile-time against a `ConfigContext` (`src/Eval/ConfigContext.cc`):
options (with `-D` overrides applied and leftovers diagnosed `C002`),
variables, conditions (only the taken branch lowers), interpolation,
attributes, `check` probes, dependency discovery (`pkg-config`), and fetches
(`git clone` into `.melon/deps`). Expression evaluation lives in
`src/Eval/Evaluator.cc`; the value universe (`bool` / `int` / `string` /
string-array) and its comparison rules live in `src/Eval/Value.cc`;
compiler detection and probe compilation live in `src/Eval/ProbeEngine.cc`.

### 5.1 BuildGraph

The output shape is fully resolved and flat:

```
BuildGraph
├─ project_name, project_version, languages, root_dir
├─ default_cpp_std / default_c_std / default_fortran_std, default_pic
├─ targets        : [BuildTarget*]
├─ dependencies   : [ExternalDependency*]  (resolved: found, cflags, libs, source_dir)
├─ generates      : [GenerateRule*]        (inputs, outputs, interpolated command)
├─ tests          : [TestCase]
├─ installs       : [InstallRule]
├─ raw_blocks     : [RawBlock]             (backend-tagged, dedented)
└─ messages       : [string]               (transpile-time output for the CLI)

BuildTarget
├─ type, name, span, root_dir
├─ sources                                : [SourceFile]  (generated flag)
├─ include_dirs, defines, compile_options : typed and visibility-tagged lists
├─ link_options                           : [LinkLibrary] (raw flags + visibility)
├─ link_libraries                         : [LinkLibrary] (deps strings + visibility)
├─ dependencies                           : [Dependency]  (target* + visibility)
├─ external_dependencies                  : [ExternalDependencyRef]
├─ generate_edges                         : [GenerateRule*]
├─ aliases                                : [string]
├─ cxx_standard, c_standard, fortran_standard, pic, output_name, install
└─ native_blocks                          : [RawBlock]    (tagged, target-local)
```

Targets lower when their declaration is reached (evaluation order is
correct for property values), but `deps` identifier wiring is deferred to a
`wire_pending()` pass at the end so forward references and targets declared
inside conditionals resolve against the final shell set. A name that
resolves to a conditionally-excluded target is an error (`S006`).

### 5.2 Subdir Lowering

`visit_subdir` switches the current unit (and with it the path root) and
walks the child file's statements inline, so evaluation order across files
matches the textual position of each `subdir` statement.

### 5.3 Graph Validation Passes

`GraphValidationManager` (`src/Graph/GraphValidationManager.cc`) runs:

1. **GraphNormalizationPass** — canonicalizes filesystem paths (re-rooting relatives at the declaring file's directory, never for generated sources) and sorts dependency, define, and include lists so the rendered output is deterministic.
2. **GlobExpansionPass** — resolves `*`/`?`/`**` patterns in target sources into concrete file lists via `Melon::expand_glob` (`src/Support/Glob.cc`). Patterns that match zero files emit `G006 NoGlobMatch` (Warning) and are removed from the source vector. Generated sources are never globbed.
3. **SelfDependencyPass** — flags `deps [self]` (`G001`).
4. **CycleDetectionPass** — flags `a → b → a` chains (`G002`).
5. **FilesystemValidationPass** — checks that every source path exists (`G003`; generated sources skip), is not duplicated (`G004`), every `include_dirs` path exists (`G005`), and every install file exists (`G003`).

The order matters in two specific places: normalization runs first so the cycle and dedup checks operate on canonical paths, and glob expansion runs after normalization (so patterns are absolute) but before filesystem validation (so the existence check sees the expanded list rather than the patterns).

## 6. Backend Lowering and Emission

### 6.1 BackendGraph

`BackendLoweringPass` (`src/Backend/BackendLoweringPass.cc`) translates `BuildGraph` into a `BackendGraph`: same shape, but with `std::filesystem::path` source/include types, index-based references into the `dependencies` and `generates` vectors (value copies — no graph pointers), and remapped `run` pointers on tests. The split exists so future backends can add their own per-target fields without polluting the semantic IR.

### 6.2 BackendValidationPassManager

Currently runs only `CMakeValidationPass`:

- `B001` — backend target kind not supported (none currently rejected).
- `B002` — invalid lowered state (e.g. a dependency with a null target pointer).
- `B004` — target name violates CMake identifier rules.

### 6.3 CMakeBackend Emission

`src/Backend/Backends/CMakeBackend.cc`. Single-pass, line-oriented writer with a fixed timestamped header. Everything it receives is already resolved, so emission is mechanical. Mapping rules:

**Graph level**

| BuildGraph field | Emitted CMake |
|---|---|
| `project_name` / `project_version` / `languages` | `project(<name> [VERSION v] [LANGUAGES C CXX Fortran])` |
| any install rules | `include(GNUInstallDirs)` |
| `dependencies` (system) | `find_package(<pkg> [version] [REQUIRED] [COMPONENTS ...])` |
| `dependencies` (fetched) | `add_subdirectory(.melon/deps/<name>)` — sources were cloned at transpile time |
| `raw_blocks` tagged `cmake` | verbatim, dedented |
| `generates` | `add_custom_command(OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/... COMMAND sh -c "..." DEPENDS ...)` |
| `tests` | `enable_testing()` + `add_test(NAME ... COMMAND <target> [args])` + `set_tests_properties(... TIMEOUT n)` |
| `installs` + targets with `install` | `install(TARGETS ...)`, `install(DIRECTORY/FILES ... DESTINATION ...)` |

**Targets**

`executable` → `add_executable`. `static_library` → `add_library(... STATIC ...)`. `shared_library` → `add_library(... SHARED ...)`. `interface` → `add_library(... INTERFACE)`. Source paths render relative to the project root when under it (the generated file is portable and commit-able); generated sources render under `${CMAKE_CURRENT_BINARY_DIR}`. Per-target lists are emitted in this order, each call carrying the appropriate `PUBLIC`/`PRIVATE`/`INTERFACE` keyword:

| Melon field | CMake call |
|---|---|
| `include_dirs` | `target_include_directories` |
| `defines` | `target_compile_definitions` |
| `compile_options` | `target_compile_options` |
| `link_options` | `target_link_options` |
| `dependencies` | `target_link_libraries` (target names) |
| `external_dependencies` | `target_link_libraries` (`links` or `<name>::<name>`; separate call) |
| `link_libraries` | `target_link_libraries` (raw names; separate call) |
| standards, `pic`, `output_name` | `set_target_properties(... PROPERTIES ...)` |
| `aliases` | `add_library(<alias> ALIAS <target>)` per name; suppressed on executables |

The visibility split is handled by a shared `emit_visibility_groups<T>` template so adding a new visibility-aware list property is one new field on `BuildTarget`/`BackendTarget` plus one call to the helper.

### 6.4 CMake Backend Caveats

- **`aliases` are dropped on executables.** CMake forbids `add_library(... ALIAS executable)`.
- **System-dependency probing vs `find_package`.** `<dep>.found` and version checks use `pkg-config` at transpile time, while the emitted `find_package` re-discovers at configure time and is more capable (config-mode packages without `.pc` files). A package visible only to CMake reports `found == false` at transpile time — gate optional usage accordingly.
- **Fetch is git-only.** `url`/`hash` archive fetch is reserved (`G008` if used).
- **Raw blocks with other tags are dropped silently** — that is their documented semantics, not a warning.
- **Configure-time knobs do not exist in the output.** Options were evaluated at transpile time; to change them, re-run `melon backend -Dname=value` and regenerate.

### 6.5 NinjaBackend

`src/Backend/Backends/NinjaBackend.cc` (emission) + `src/Backend/Passes/NinjaValidationPass.cc` (validation). Ninja is a build *executor*: it consumes fully-baked commands, inputs, and outputs. That matches the graph exactly — the configure step already resolved every option, condition, probe, and fetch, so the old "skipped constructs" table is gone.

**What it emits** for each target:

```
rule cxx_compile
  command = $cxx $cflags $defines $includes -MMD -MT $out -MF $out.d -c $in -o $out
  depfile = $out.d
  deps = gcc

cflags_<target> = -std=c++23 -Wall -fPIC
defines_<target> = -DAPI_VERSION=1
includes_<target> = -Iinclude

build $builddir/obj/<target>/<src>.o: cxx_compile <src>
  cflags = $cflags_<target>
  defines = $defines_<target>
  includes = $includes_<target>

build $builddir/<output>: link_exe|link_static|link_shared <objs...> <dep archives...>
  libs = $libs_<target>
```

Plus: phony convenience rules per target and alias; a per-generate `rule generate_<name>` + `build $builddir/<outputs>: ... <inputs>` edge (generated sources compile as ordinary edges of the consumer); `rule run_test` + a `test` phony; `install_file`/`install_exec` rules + an `install` phony driven by a `prefix` variable (default `/usr/local`); `raw ninja` blocks verbatim; a `default` statement covering the real target outputs (test/install stay opt-in).

**Visibility propagation.** `compute_effective(target)` walks the dependency graph one hop. For each direct dep (target or external), its PUBLIC and INTERFACE entries fold into the consumer's flags. PRIVATE stays with the declaring target. Multi-hop transitive propagation is a known limitation.

**External dependencies.** pkg-config `cflags` fold into the compile line, `libs` into the link line. A required dependency that pkg-config could not find is a hard `B005` error from the validation pass; a fetched dependency with no `melon.build` of its own warns (`B003`) and is skipped.

**Link-entry mapping.** `deps [ "pthread" ]` → `-lpthread`. `deps [ "fmt::fmt" ]` → `-lfmt` (namespace stripped). Values starting with `-`, or containing `/`, pass through verbatim.

**Interface targets** become `build <name>: phony` (no inputs). They contribute usage requirements via the visibility walk but have no buildable output.

## 7. Diagnostics Subsystem

`Diagnostic` (`include/Melon/Diagnostics/Diagnostic.hpp`) is a value type carrying severity, code, message, labels (primary + secondary spans), notes, optional help text, and fix-its. `DiagnosticBuilder` provides a fluent API for construction.

Rendering is handled by `DiagnosticRenderer` (`src/Diagnostics/DiagnosticRenderer.cc`). It supports color and Unicode, both toggleable from the CLI (`--no-color`, `--ascii`). `SourceManager` resolves spans back to filename, line, and column for display; spans use byte offsets internally.

The suggestion engine (`src/Support/SuggestionEngine.cc`) wraps a Levenshtein distance (`src/Support/StringDistance.cc`) with a configurable maximum (default 3). Callers gather candidate strings themselves; the engine just picks the closest. Currently used by `S002`, `S003`, `S008`, `S009`, and `P001`.

### 7.1 Filtering Pipeline

`DiagnosticFilter` (`include/Melon/Diagnostics/DiagnosticFilter.hpp`) holds the user's display policy: a set of suppressed codes, plus `warnings_as_errors`, `hide_warnings`, `hide_notes`. `effective(d)` returns the severity the renderer should use, or `nullopt` to drop the diagnostic. `parse_code(string)` resolves textual codes (e.g. `"S002"`) into the enum via a static array of every known code — kept in sync with `ErrorCodes.hpp` manually; missing entries surface in the unit tests via the `parse_code` round-trip checks.

`DiagnosticReporter` (`src/CLI/DiagnosticReporter.cc`) is the single funnel through which CLI commands render diagnostics. Each `render_*` entry point takes a `DiagnosticFilter` and returns a `DiagnosticReportSummary` whose `had_errors` flag tells the caller whether any error-class diagnostic survived the filter — used by `Sema.cc`, `Graph.cc`, and `Backend.cc` to honour `--Werror` without reaching into the loop.

### 7.2 Backend-Emitted Diagnostics

The `Backend` base class (`include/Melon/Backend/Backend.hpp`) exposes a `diagnostics()` accessor returning a `const std::vector<Diagnostic>&`. Neither backend emits diagnostics from `emit()` — every check lives in the backend's validation pass (NinjaValidationPass owns `B003`/`B005`), so there is exactly one reporting path. The `Backend` command renders `backend->diagnostics()` after `emit()` through `DiagnosticReporter::render_list` regardless, so the channel stays available for genuinely emit-time-only failures.

## 8. CLI Architecture

Entry point in `src/main.cpp` delegates to `CLIApplication::run` (`src/CLI/CLIApplication.cc`). The application owns the CLI11 parser, registers subcommands from a table, and dispatches into one `run_*_command` per subcommand (defined under `src/CLI/Commands/`). The frontend pipeline stages are exposed as separate subcommands so the inspection workflow (`lex` / `parse` / `ast` / `ast-json` / `sema` / `graph` / `backend`) maps one-to-one to compiler stages.

The help/version banner content lives in `include/Melon/CLI/About.hpp`. The custom help formatter (`src/CLI/CliFormatter.cc`) wraps the CLI11 defaults in a framed banner that can be suppressed with `--no-banner`.

## 9. Profiling

The optional `--profile` flag enables `PipelineProfiler` (`src/Support/PipelineProfiler.cc`). It is a global singleton that records wall-time and process RSS deltas around each pipeline stage; the report is printed on shutdown. Disabled by default. The full design, the RAII Scope contract, the RSS-reading rules, and the extension points (per-pass profiling, JSON output, sub-stage trees, multi-run aggregation) are documented in `Profiling.md`.

## 10. Adding a New Backend

The Backend interface (`include/Melon/Backend/Backend.hpp`) is a single `emit(stream, BackendGraph)` virtual. To add a new backend:

1. Implement a new `Backend` subclass under `src/Backend/Backends/`.
2. Add a string name for it to `available_backends()` in `src/CLI/Commands/Backend.cc` and a corresponding branch in the factory there.
3. Add a backend-specific validation pass (if needed) and wire it into `BackendValidationPassManager`.

Nothing else in the pipeline needs to know about the new backend. The `BackendGraph` IR is the contract.

## 11. Adding a New Statement or Property

- **New statement**: extend `TokenType` and the lexer keyword table; add an AST node; extend `ASTNodeKind`, `ASTVisitor`, `RecursiveASTVisitor`, `ASTPrinter`, `ASTJsonDumper`; add a `parse_<name>` method and dispatch it from `parse_statement` (plus `synchronize()`); add a `visit_<name>` to `DeclarationPass`/`BindingPass` as appropriate; lower it in `GraphLoweringPass` (evaluating any expressions through the `Evaluator`); emit it from the backends.
- **New built-in property**: add an entry to `BuiltinProperties::BuiltinProperties` with name, semantic type, array-ness, visibility support, and scope. `PropertyValidationPass` picks it up automatically; evaluation and graph emission need a branch in `GraphLoweringPass::lower_target_property` / `lower_project_property`, a `BuildTarget`/`BackendTarget` field, and emission in each backend.

## 12. Bootstrap

The project builds itself: `melon.build` (+ `tests/melon.build`) is the Melon source that lowers to the checked-in `CMakeLists.txt`. After modifying the source list, regenerate with:

```
# compiles the current transpiler
cmake --build build --target melon

# bootstraps the build system
build/melon backend melon.build -o CMakeLists.txt
```

Fetched dependencies land in `.melon/deps/` (git-cloned at transpile time, gitignored), so regeneration needs network only on the first run.
