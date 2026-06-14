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
  │
  ▼
SemanticPassManager
    ├─ DeclarationPass         (build symbol tables)
    ├─ BindingPass             (resolve identifiers)
    └─ PropertyValidationPass  (typecheck property values)
  │
  ▼
GraphLoweringPass ────► BuildGraph (semantic-level IR)
  │
  ▼
GraphValidationManager
    ├─ GraphNormalizationPass  (canonicalize paths, sort deps)
    ├─ SelfDependencyPass      (G001)
    ├─ CycleDetectionPass      (G002)
    └─ FilesystemValidationPass (G003-G005)
  │
  ▼
BackendLoweringPass ──► BackendGraph (backend-specific IR)
  │
  ▼
BackendValidationPassManager
    └─ CMakeValidationPass     (B001, B002, B004)
  │
  ▼
CMakeBackend.emit ─────► CMakeLists.txt text
```

The earlier CLI subcommands (`lex`, `parse`, `ast`, `sema`, `graph`) stop the pipeline at the named stage and print the IR of that stage. Diagnostics from any stage halt the pipeline before the next stage runs.

The pipeline driver lives in `src/CLI/FrontendPipeline.cc`. Each stage caches its result on a `FrontendResult` so subsequent CLI calls can resume rather than re-run.

## 2. Lexer

Hand-written, single-pass, single-character lookahead (`peek(1)` for two-char operators). Source: `src/Lexer/Lexer.cc`.

- Keywords are recognized by tokenizing an identifier first, then looking it up in a static table.
- String escapes are validated inline; invalid escapes produce `L003` but parsing of the literal continues.
- Raw blocks are lexed as a single `RawBlock` token. The lexer counts brace depth so a raw block containing `{ }` survives intact. The token payload is the raw block's body, exclusive of the outer braces.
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
parse_comparison  → parse_unary        ( (`<`|`>`|`<=`|`>=`) parse_unary  )*
parse_unary       → (`!` | `not`) parse_unary  |  parse_primary
parse_primary     → `(` parse_expression `)`
                 |  parse_array
                 |  parse_identifier_expression
                 |  parse_literal
```

All operator nodes are left-associative. Parentheses are not preserved as AST nodes; precedence is captured by tree shape alone.

### 3.2 Memory Model

All nodes are allocated through `ASTContext::make<T>()`, which stores them in a `std::vector<std::unique_ptr<ASTNode>>`. Lifetimes are bulk-bound to the context, so a `TranslationUnit` is valid only while its `ASTContext` is alive. Tests and visitors must respect this.

## 4. Semantic Analysis

Implemented in `src/Sema/Passes/`. Driven by `SemanticPassManager`. Each pass derives from `RecursiveASTVisitor` and contributes its own diagnostics vector.

### 4.1 DeclarationPass

Walks every `project`, `namespace`, and target declaration and inserts a `Symbol` into the enclosing `Scope`. Records each declaration in `SemanticContext::m_references` along with its fully qualified name (used later by the suggestion engine and by `BindingPass` for cross-namespace hints). Duplicate symbols within a scope emit `S001` or `S011`.

### 4.2 BindingPass

Walks every `IdentifierNode` and `QualifiedIdentifierNode`, resolves it against the current scope chain, and stores the resolved `Symbol*` and `SymbolKind` on the node. Failures emit:

- `S002` for unresolved bare identifiers,
- `S008` for unresolved qualified identifiers,
- `S009` for unknown namespace segments,
- `S010` when a non-namespace symbol appears before `::`.

`S002`, `S008`, and `S009` use `nearest_string` (`src/Support/SuggestionEngine.cc`) over scope-derived candidate pools to surface "did you mean" hints.

### 4.3 PropertyValidationPass

For each `PropertyNode`, looks the property name up in the `BuiltinProperties` registry (`src/Sema/BuiltinProperties.cc`). On hit, runs `TypeResolver` over the value and validates kind, array-ness, and (for `depends`) the resolved symbol kind. On miss, emits `S003` with a typo suggestion. Failures emit `S004`–`S007`.

`TypeResolver` (`src/Sema/TypeResolver.cc`) maps `ExpressionNode` to `ResolvedType`. Both `UnaryOpNode` and `BinaryOpNode` resolve to `Boolean`; identifiers resolve to `Identifier`; literals reflect their literal type.

### 4.4 Symbol Table

`SymbolTable` (`src/Sema/SymbolTable.cc`) owns the root `Scope`. Each `Scope` is a `std::unordered_map<InternedString, Symbol>` with a parent pointer. Lookups walk the chain; `lookup_local` does not. Helper methods `local_names()`, `local_names_of_kind()`, `visible_names()`, `visible_names_of_kind()` exist to feed the suggestion engine.

`SymbolKind` values: `Project`, `Namespace`, `Target`, `Property`, `Variable`, `BuiltinProperty`, `BuiltinFunction`. `DeclarationPass` produces `Project`, `Namespace`, `Target`, and (since 0.4) `Variable` — both `let` and `option` declarations register as `Variable`-kind symbols so interpolation references (`${name}`) and bare-identifier conditions (`if enable_tests { ... }`) resolve through `BindingPass`.

## 5. Graph Lowering and Validation

### 5.1 BuildGraph

The output of `GraphLoweringPass` (`src/Sema/Passes/GraphLoweringPass.cc`). Shape:

```
BuildGraph
├─ project_name   : string
├─ directives     : [BuildDirective]
└─ targets        : [BuildTarget*]

BuildTarget
├─ type, name, span
├─ sources                                : [SourceFile]
├─ include_dirs, defines, compile_options : typed and visibility-tagged lists
├─ link_libraries                         : [LinkLibrary]      (raw names + visibility)
├─ dependencies                           : [Dependency]       (target* + visibility)
├─ aliases                                : [string]
├─ cxx_standard, c_standard, fortran_standard : optional<int>
├─ native_blocks                          : verbatim CMake strings
└─ directives                             : [BuildDirective]   (target-local)
```

`BuildDirective` is the common envelope for `option`, `let`, `message`, `raw`, `if/else`, `include`, `fetch_content`, and `package`. It carries `kind`, `name`, `value`, optional `description`, `then_directives`, `else_directives`, and a generic `arguments` key/value list (used by `fetch_content`).

The lowering pass runs in two phases: first it declares every target so cross-references work, then it walks bodies to lower properties and statements.

### 5.2 Conditional Lowering

The condition expression is rendered to a CMake-syntax string by `GraphLoweringPass::expression_to_string`. This is the only place where Melon operator syntax is translated to CMake operator syntax. The function tracks precedence and adds parentheses when a child binds looser than its parent so the CMake parser regroups the tree identically. See section 6.3 for the operator table.

### 5.3 Graph Validation Passes

`GraphValidationManager` (`src/Graph/GraphValidationManager.cc`) runs:

1. **GraphNormalizationPass** — canonicalizes filesystem paths and sorts dependency, define, and include lists so the rendered output is deterministic.
2. **GlobExpansionPass** — resolves `*`/`?`/`**` patterns in target sources into concrete file lists via `Melon::expand_glob` (`src/Support/Glob.cc`). Patterns that match zero files emit `G006 NoGlobMatch` (Warning) and are removed from the source vector. Resolved entries inherit the pattern's source span so downstream diagnostics still point at the user's `.melon` line.
3. **SelfDependencyPass** — flags `depends [self]` (`G001`).
4. **CycleDetectionPass** — flags `a → b → a` chains (`G002`).
5. **FilesystemValidationPass** — checks that every source path exists (`G003`), is not duplicated (`G004`), and that every `include_dirs` path exists (`G005`).

The order matters in two specific places: normalization runs first so the cycle and dedup checks operate on canonical paths, and glob expansion runs after normalization (so patterns are absolute) but before filesystem validation (so the existence check sees the expanded list rather than the patterns).

## 6. Backend Lowering and Emission

### 6.1 BackendGraph

`BackendLoweringPass` (`src/Backend/BackendLoweringPass.cc`) translates `BuildGraph` into a `BackendGraph` whose shape mirrors the build graph but uses backend-specific value types (`std::filesystem::path` for paths, raw strings for defines). The split exists so future backends can add their own per-target fields without polluting the semantic IR.

### 6.2 BackendValidationPassManager

Currently runs only `CMakeValidationPass`:

- `B001` — backend target kind not supported (none currently rejected).
- `B002` — invalid lowered state (e.g. a dependency with a null target pointer).
- `B004` — target name violates CMake identifier rules.

### 6.3 CMakeBackend Emission

`src/Backend/Backends/CMakeBackend.cc`. Single-pass, line-oriented writer with a fixed timestamped header. Mapping rules:

**Directives**

| BuildDirectiveKind | Emitted CMake                                                |
|--------------------|--------------------------------------------------------------|
| `Option`           | `option(<name> "<description>" ON|OFF)`                      |
| `Variable`         | `set(<name> <value>)`                                        |
| `Message`          | `message(STATUS "<value>")`                                  |
| `NativeBlock`      | `<value>` verbatim, newline-terminated                       |
| `Conditional`      | `if(<value>) ... [else() ...] endif()`                       |
| `Include`          | `include(<quoted path>)`                                     |
| `FetchContent`     | `include(FetchContent); FetchContent_Declare(...); FetchContent_MakeAvailable(...)` |
| `Package`          | `find_package(<name> REQUIRED)`                              |

**Targets**

`executable` → `add_executable`. `static_library` → `add_library(... STATIC ...)`. `shared_library` → `add_library(... SHARED ...)`. `interface` → `add_library(... INTERFACE)` with no `sources` line. Per-target lists are emitted in this order, each call carrying the appropriate `PUBLIC`/`PRIVATE`/`INTERFACE` keyword:

| Melon field        | CMake call                                          |
|--------------------|-----------------------------------------------------|
| `include_dirs`     | `target_include_directories`                        |
| `defines`          | `target_compile_definitions`                        |
| `compile_options`  | `target_compile_options`                            |
| `depends`          | `target_link_libraries` (target names)              |
| `link_libraries`   | `target_link_libraries` (raw names; separate call)  |
| `cxx_/c_/fortran_standard` | `set_target_properties(... PROPERTIES ...)` |
| `aliases`          | `add_library(<alias> ALIAS <target>)` per name; suppressed when target type is `Executable` |

The visibility split is handled by a shared `emit_visibility_groups<T>` template in `CMakeBackend.cc` so adding a new visibility-aware list property is one new field on `BuildTarget`/`BackendTarget` plus one call to the helper.

**String interpolation.** `InterpolatedStringNode` segments are stitched back together by `GraphLoweringPass::expression_to_string` into a CMake string literal with `${name}` for interpolation segments. CMake substitutes at configure time, so the backend itself does no work. `FilesystemValidationPass` skips any source or include-dir path containing `${` — those values cannot be checked until CMake resolves them.

**Conditional operators**

The lowering pass produces strings the backend writes literally. The mapping is:

| Melon            | CMake                          |
|------------------|--------------------------------|
| `!x`, `not x`    | `NOT x`                        |
| `a && b`, `a and b` | `a AND b`                   |
| `a \|\| b`, `a or b` | `a OR b`                   |
| `a == b`         | `a STREQUAL b`                 |
| `a != b`         | `NOT (a STREQUAL b)`           |
| `a < b`          | `a LESS b`                     |
| `a > b`          | `a GREATER b`                  |
| `a <= b`         | `a LESS_EQUAL b`               |
| `a >= b`         | `a GREATER_EQUAL b`            |
| `(expr)`         | `(expr)` (only when needed)    |

Precedence used for paren insertion mirrors CMake's `if()`: `OR < AND < NOT < comparison < atom`.

### 6.4 CMake Backend Caveats

These are the corners where Melon's surface language and CMake's actual semantics do not align one-to-one. They are not bugs; they are intentional design points.

- **`==` is always string comparison.** Emitted as `STREQUAL`, never `EQUAL`. CMake's `EQUAL` requires both sides to be numeric; since most identifiers in Melon resolve to CMake variables (which are always strings at evaluate time), `STREQUAL` is the predictable choice. To compare numerically, use `<`/`>`/`<=`/`>=`, which emit `LESS`/`GREATER`/`LESS_EQUAL`/`GREATER_EQUAL`.
- **`!=` has no direct CMake operator.** It lowers to `NOT (a STREQUAL b)`. The parentheses are mandatory because `NOT` binds tighter than the surrounding logical operators; without them, `a != b and c` would regroup wrongly.
- **String literals in conditions are emitted unquoted.** `target_os == "Linux"` becomes `target_os STREQUAL Linux`. CMake accepts unquoted text as a literal in `if()`. This is consistent with how `let target_os = "Linux"` lowers to `set(target_os Linux)`.
- **No version comparison.** CMake's `VERSION_LESS`/`VERSION_EQUAL` family is not surfaced. Drop to a raw block for version arithmetic.
- **Raw-block `@WS:N` is sticky.** Once set, it applies to every subsequent line in the same raw block until `@WS:off` or the block ends. This includes blank lines (which are still considered for indentation purposes; an explicit blank line yields a blank line in the output, not N spaces).
- **`fetch_content` unrecognized keys are uppercased and forwarded.** This makes any `FetchContent_Declare` keyword reachable from Melon, but the inverse — Melon-level type checking on those keys — does not happen. Misspelling an option will silently produce invalid CMake.
- **`include` does not check the included file exists.** That is a filesystem concern handled by CMake at configure time, not by Melon at transpile time.
- **`interface` targets reject `sources`.** This is enforced by the lowering pass, not the parser; the diagnostic is `B001`-class.
- **Language standards have two lowerings.** `cpp_standard 23` at project scope synthesises a `Variable` directive (`set(CMAKE_CXX_STANDARD 23)`); at target scope it lives on the `BuildTarget` and emits via `set_target_properties(... PROPERTIES CXX_STANDARD 23)`. The scope check happens in `lower_directive` (project case) and in `visit_property` (target case).
- **`aliases` are dropped on executables.** CMake forbids `add_library(... ALIAS executable)`. The CMake backend silently skips the alias rather than emit invalid CMake. A future `B005`-class diagnostic could surface this at validation time.
- **`link` and `depends` emit separate `target_link_libraries` calls.** Both groups go to the same CMake command, but keeping them in separate calls preserves the source-level distinction in the emitted file and keeps any future per-group post-processing tractable.
- **Unresolved interpolation names are warnings.** `${MELON_FOO}` references a CMake variable Melon cannot see. The pipeline continues; the typo hint still runs against visible Melon symbols. The bare-identifier path (`if some_var { ... }`) follows the same rule.

### 6.5 NinjaBackend

`src/Backend/Backends/NinjaBackend.cc` (emission) + `src/Backend/Passes/NinjaValidationPass.cc` (validation). Selected with `melon backend --name ninja <file>`. Ninja is a build *executor*, not a generator; it expects fully-baked commands, inputs, and outputs. Melon's language surface is largely CMake-shaped (configure-time `if`, `option`, `let`, `${var}` expansion, `find_package`, raw blocks), so NinjaBackend accepts a strict subset and surfaces everything else as a `# skipped (no Ninja equivalent): ...` comment. The matching `B003` Warning diagnostics are produced by `NinjaValidationPass`, which runs before emit; see `docs/Backends.md` for the architectural framing of validation-vs-emit and the full subset table.

**What it emits** for each target:

```
rule cxx_compile
  command = $cxx $cflags $defines $includes -MMD -MT $out -MF $out.d -c $in -o $out
  depfile = $out.d
  deps = gcc

cflags_<target> = -std=c++23 -Wall
defines_<target> = -DAPI_VERSION=1
includes_<target> = -Iinclude

build $builddir/obj/<target>/<src>.o: cxx_compile <src>
  cflags = $cflags_<target>
  defines = $defines_<target>
  includes = $includes_<target>

build $builddir/<output>: link_exe|link_static|link_shared <objs...> <dep archives...>
  libs = $libs_<target>
```

Plus phony convenience rules: every target gets `build <name>: phony $builddir/<output>`, and each entry in `aliases [ ... ]` becomes its own phony.

**Visibility propagation.** `compute_effective(target)` walks the dependency graph one hop. For each direct dep, its PUBLIC and INTERFACE entries (include_dirs, defines, compile_options, link) are folded into the consumer's per-target flags. PRIVATE stays with the declaring target. INTERFACE-on-self stays out of self's own compile commands. Multi-hop transitive propagation is a known limitation — for the common case of a flat dependency layer it produces correct flag ordering; for deep chains the user must declare intermediate hops explicitly.

**Link-entry mapping.** `link [ "pthread" ]` → `-lpthread`. `link [ "fmt::fmt" ]` → `-lfmt` (best-effort: namespace stripped). Values starting with `-`, or containing `/`, pass through verbatim so users can spell out absolute archive paths or raw linker flags.

**Interface targets** become `build <name>: phony` (no inputs). They contribute usage requirements via the visibility walk but have no buildable output.

**What is intentionally not supported** (each gets a skip comment in the output):

| Melon construct | Reason |
|---|---|
| `option` | CMake configure-time concept; no Ninja equivalent. |
| `let` | Ditto — Melon cannot resolve user-controlled values at transpile time. |
| `message` | Configure-time print. |
| `if` / `else` | Configure-time control flow. Build-time conditionals require generator-side logic Ninja does not have. |
| `raw { ... }` | Verbatim CMake syntax. |
| `fetch_content` | Requires a downloader and a generator. |
| `package` | No `find_package` analogue. |
| Conditional target properties (`TargetProperty` directives) | Depend on `if` evaluation. |
| Target `native_blocks` | Raw CMake on a target. |

A user who needs these features should stay with the CMake backend. NinjaBackend is most useful for projects that want a fast, direct build with no configure step — typically applications whose flags are static and whose dependencies are either bundled or system-installed.

## 7. Diagnostics Subsystem

`Diagnostic` (`include/Melon/Diagnostics/Diagnostic.hpp`) is a value type carrying severity, code, message, labels (primary + secondary spans), notes, optional help text, and fix-its. `DiagnosticBuilder` provides a fluent API for construction.

Rendering is handled by `DiagnosticRenderer` (`src/Diagnostics/DiagnosticRenderer.cc`). It supports color and Unicode, both toggleable from the CLI (`--no-color`, `--ascii`). `SourceManager` resolves spans back to filename, line, and column for display; spans use byte offsets internally.

The suggestion engine (`src/Support/SuggestionEngine.cc`) wraps a Levenshtein distance (`src/Support/StringDistance.cc`) with a configurable maximum (default 3). Callers gather candidate strings themselves; the engine just picks the closest. Currently used by `S002`, `S003`, `S008`, `S009`, and `P001`.

### 7.1 Filtering Pipeline

`DiagnosticFilter` (`include/Melon/Diagnostics/DiagnosticFilter.hpp`) holds the user's display policy: a set of suppressed codes, plus `warnings_as_errors`, `hide_warnings`, `hide_notes`. `effective(d)` returns the severity the renderer should use, or `nullopt` to drop the diagnostic. `parse_code(string)` resolves textual codes (e.g. `"S002"`) into the enum via a static array of every known code — kept in sync with `ErrorCodes.hpp` manually; missing entries surface in the unit tests via the `parse_code` round-trip checks.

`DiagnosticReporter` (`src/CLI/DiagnosticReporter.cc`) is the single funnel through which CLI commands render diagnostics. Each `render_*` entry point takes a `DiagnosticFilter` and returns a `DiagnosticReportSummary` whose `had_errors` flag tells the caller whether any error-class diagnostic survived the filter — used by `Sema.cc`, `Graph.cc`, and `Backend.cc` to honour `--Werror` without reaching into the loop.

### 7.2 Backend-Emitted Diagnostics

The `Backend` base class (`include/Melon/Backend/Backend.hpp`) exposes a `diagnostics()` accessor returning a `const std::vector<Diagnostic>&`. NinjaBackend pushes a `B003 UnsupportedBackendFeature` warning per skipped construct (option, let, message, if/else, raw, include, fetch_content, package, TargetProperty) with the originating `BuildDirective.span` as the primary label. The `Backend` command in the CLI fetches these after `emit()` and pipes them through `DiagnosticReporter::render_list` so they ride the same `--suppress` / `--Werror` rails as the parser- and sema-level diagnostics. `BuildDirective.span` is populated uniformly in `GraphLoweringPass::lower_directives` from `statement->span`, so any future backend that wants to attribute "I cannot express this" warnings already has the source location for free.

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

- **New statement**: extend `TokenType` and lexer keyword table; add an AST node (statement or expression as appropriate); extend `ASTNodeKind`, `ASTVisitor`, `RecursiveASTVisitor`, `ASTPrinter`, `ASTJsonDumper`; add a `parse_<name>` method and dispatch it from `parse_statement`; add a `visit_<name>` to `GraphLoweringPass` that produces a `BuildDirective` (introducing a new `BuildDirectiveKind` if no existing one fits); emit it from `CMakeBackend`.
- **New built-in property**: add an entry to `BuiltinProperties::BuiltinProperties` with name, semantic type, array-ness, and optional symbol-kind constraint. The existing `PropertyValidationPass` and `GraphLoweringPass` paths pick it up automatically if the new property maps to an existing `BuildTarget` field; otherwise add a field and emit logic in the CMake backend.

## 12. Bootstrap

The project builds itself: `CMake-bootstrap.melon` is the Melon source that lowers to the checked-in `CMakeLists.txt`. After modifying the source list, regenerate with:

```
# compiles previous transpiler code of melon
cmake --build build --target melon

# bootstraps the current build system
build/melon backend --name cmake CMake-bootstrap.melon -o CMakeLists.txt
```
