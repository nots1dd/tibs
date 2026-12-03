# Melon — A Transpiler for Build Systems

Melon is a high-level, declarative DSL that transpiles build logic into existing
build systems. Today it emits CMake and Ninja; Make and Meson are planned.
It is the transpiler core of the tibs toolchain
(`Transpiler Infrastructure for Build Systems`).

Melon is the configure step: options, conditionals, host and
compiler facts, feature checks, dependency discovery, and fetches all
evaluate at transpile time, so every backend receives a flat, concrete build
graph. This is the current (and only) language model — it was developed
under the name "v2" and is now simply *Melon*.

This document is an overview of the idea, the implementation and the scope of
the project, and closes with a note on porting the transpiler to OCaml.

## 1. The Idea

Writing and maintaining build logic is tedious and backend-locked. CMake is
verbose and hard to read, Make and Autoconf are another syntax entirely, and without 
a meta build system it is impossible to use incredible tools like Ninja. Thus,
every project ends up re-learning the same logic in a different dialect. Moving
a project between build systems means rewriting the build entirely due to syntacical 
and semantical differences between each and every framework that attempts to solve this problem.

Whether it is a lower or meta build system, each one has its own merits and flaws (pick your poison) but the 
core problem remains the same: the C/C++ build ecosystem is fragmented and is very loosely 
held on by CMake (in our opinion). The solution is not straightforward we admit, as adding 
another build system to the plethora of options isn't the right way and so we came up with a 
plausible solution.

Melon's answer: **write the build once, in one clean declarative language, and
emit it to whichever backend your project runs on.** The language is high level
and easy to read, and the transpiler takes care of the mechanical lowering. The point is 
to be able to unify build systems logic to the language level, and let Melon lower it to 
either another meta build system (like CMake) or directly compile through lower level build 
systems like Ninja.

If you do not understand why this is needed, ask yourself this: why does a meta build system need 
to be turing complete? Guess what CMake is turing complete! It does not need to be able to solve 
every computational problem yet it can. Taking a look at modern ergonomic alternatives like cargo or 
dune and we can see how bad C/C++ project management ecosystems have it. This argument is not very 
straightforward however, as there are a lot of legacy related problems it resolves and that nudged cmake
from being a simple configuration tool to what it is today.

Buck or Bazel seem to be better as they are more declarative and easy to understand. However, these 
are not the top choices for a cross platform project so they are not supported as heavily as CMake.

The point is not to replace CMake or any other build system. Legacy systems will
keep powering C/C++ projects for a long time. Melon sits *above* them as a
higher-level interface — you still get CMake's full power, but you write it in
Melon instead of fighting the raw syntax.

To keep that goal honest, a few things Melon deliberately is **not**:

- **Not Turing-complete.** There are no loops, functions, or arithmetic outside
  conditions. Build logic is mostly declarative; Melon stays that way.
- **Not a package manager.** Dependency resolution lives in `tibs`, never in
  Melon. `dependency { fetch { ... } }` is declarative source acquisition,
  nothing more.
- **Not a CMake replacement.** Anything Melon cannot express belongs in a
  `raw { ... }` block — verbatim backend syntax escaped from the language. The
  escape hatch is a design feature, not a workaround. It is what keeps Melon a
  *modular* emitter instead of a CMake-only syntax.

## 1.1 The Core Insight

Any build tool serving a C/C++ project manipulates the same primitive
directives: source files, include directories, defines, compile options,
link options, dependency edges, generated sources, tests, install rules.
These map directly onto compiler and linker flags, so they transpile into
every backend regardless of that backend's own language semantics.

The problem with emitting configuration: configure-time constructs
(variables, options, conditionals) used to be *emitted* into the backend's
syntax, which meant lower build systems (Ninja) silently dropped them.
Today's model deletes the problem instead — the transpiler evaluates the
configuration itself and hands every backend a flat, concrete graph. The
only backend-specific surface left is the tagged `raw` block.

## 2. The Implementation

Melon is currently written in C++23 and is a hand-written compiler frontend with
a lexer, a hand-written recursive descent parser, three semantic passes, a
configure-step evaluator with a probing engine (feature checks, pkg-config,
git fetches), a graph IR with five validation passes, and a pluggable
backend layer.

Note that the language is still in its infancy and the semantics are yet to be finalized,
and as such, a lot of breaking changes are to be expected.

### 2.1 Pipeline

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
Semantic passes ──► Symbol tables + resolved AST
  ├─ DeclarationPass
  ├─ BindingPass
  └─ PropertyValidationPass
  │
  ▼
GraphLoweringPass ─► BuildGraph (semantic-level IR)
  │
  ▼
Graph validation
  ├─ normalization (paths, ordering)
  ├─ glob expansion
  ├─ self-dependency & cycle detection
  └─ filesystem checks (sources exist, no duplicates)
  │
  ▼
BackendLoweringPass ─► BackendGraph (backend-specific IR)
  │
  ▼
Backend validation → CMakeBackend / NinjaBackend .emit()
```

The CLI exposes every stage as its own subcommand (`lex`, `parse`, `ast`,
`sema`, `graph`, `backend`, `explain`), so each layer can be inspected in
isolation.

### 2.2 Architecture pillars

**Multi-stage IR.** Source becomes an AST, then a semantic `BuildGraph`, then a
backend `BackendGraph`. Each stage consumes only the previous stage's output.
The middle IR is what lets one source feed many backends.

**Validation-then-emit.** Every backend runs a read-only validation pass before
it writes a byte. Constructs a backend cannot express are flagged up front as
either *reject* (hard error) or *skip* (warning, inline `# skipped` comment in
the output). This *subset model* means "what does this backend support?" is
answerable in one file: its validation pass.

**Backend-agnostic resolution.** Conveniences like glob patterns in `sources`,
`${name}` interpolation and language standards are resolved in the graph layer,
*before* any backend sees them. Every backend consumes an identical,
already-expanded graph. Adding a new backend inherits glob expansion for free.

**Diagnostics.** Every message carries a stable code (`L` lexer, `E` parser,
`S` sema, `G` graph, `B` backend, `P` raw-block preprocessor), a source span,
optional notes and "did you mean" typo suggestions. Filters (`--suppress`,
`--Werror`, `--no-warnings`) apply uniformly across the whole pipeline.

**Determinism.** The same source always produces the same output. Maps are
sorted and dependency lists canonicalized, so generated files diff cleanly.

**Self-hosting.** Melon bootstraps itself: the checked-in `CMakeLists.txt` is
generated from `melon.build` (+ `tests/melon.build`) by a previous Melon binary.
The language is dogfooded on the real project.

## 3. The Scope

| | Today | Planned |
|---|---|---|
| **Backends** | CMake (full Melon), Ninja (everything except fetched dependencies without a `melon.build`) | Make, Meson |
| **Language** | project, targets (`executable`, `static_library`, `shared_library`, `interface`), properties with `public`/`private`/`interface` visibility, typed `option`, transpile-time `let`/`if`/`else`, `message`, `dependency` (system + `fetch`), `check` feature probes, `generate`, `test`, `install` rules, `subdir`, tagged `raw` blocks | defer mode for meta backends, build hooks (pre/post), `fetch` via url+hash |
| **Tooling** | per-stage CLI inspection, profiling (`--profile`), determinism | LSP integration, more backends |
| **Ecosystem** | tibs CLI wraps Melon for project + package management | — |

Testing is per-stage too: lexer, parser, sema, graph and backend each have their
own Catch2 test suites, plus end-to-end tests through the full pipeline.

## The Goal 

The goal for Melon can be boiled down to 2 things:

1. Make the DSL incredibly explainable with detailed visualizations of each transpiler step
2. Porting it to OCaml

## 4. Porting to OCaml

The transpiler core is a natural fit for OCaml, and there are concrete, real
reasons the rewrite would be beneficial — not for fashion, but because OCaml's
features line up exactly with the pain points the C++ implementation documents.

### 4.1 Variants + pattern matching match the IR

The AST, `BuildGraph` and `BackendGraph` are all trees of tagged node kinds.
In C++ these are class hierarchies walked by visitor/CRTP boilerplate. In OCaml
they become algebraic data types, and passes become `match` functions:

```ocaml
type target =
  | Executable  of target_body
  | StaticLib   of target_body
  | SharedLib   of target_body
  | Interface   of target_body
```

**Exhaustiveness is the headline benefit.** The compiler checks every match
covers every constructor. Today, adding a new statement or property in the C++
codebase touches roughly eight files across the lexer, parser, AST visitors,
lowering pass and backends — and it is easy to miss one silently. In OCaml, an
unhandled case simply refuses to compile. A transpiler that feeds real builds
cannot afford silent fall-through; the type system enforces what review and
tests currently police.

### 4.2 Immutability and GC remove ownership burden

The C++ design spends real effort on memory management: nodes are allocated
through an `ASTContext` that owns them, lifetimes are bulk-bound to it, and
passes must respect that. Every stage is a transformation over a tree, which is
precisely the shape functional programming and immutable data structures were
built for. OCaml's garbage collector removes the `unique_ptr`/`ASTContext`
plumbing entirely, and each pass becomes a pure function from one tree to the
next — easier to reason about and trivially testable.

### 4.3 Reliability is the product

A transpiler's output is run by every downstream build. A bug in Melon breaks
every project it touches. OCaml's type system catches whole classes of bugs at
compile time (unhandled nodes, impossible states, wrong shapes), and the
language makes it cheap to write the correctness-focused code this tool needs.

### 4.4 The ecosystem fits compiler work

OCaml is a proven language for compilers (many real compilers are written in
it), and the `dune`/`opam` toolchain is fast and frictionless for exactly this
kind of tree-walking code. The transpiler compiles to a small, fast native
binary, so the CLI stays just as snappy. If the pipeline ever gains parallelism
(per-pass, or per-file), OCaml's immutable IR makes parallel passes safe without
locking.
