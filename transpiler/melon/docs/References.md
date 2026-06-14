# Further Reading

Some material I have used in the past as references to make the transpiler, its diagnostics and the concept of subsetting a language. 

## 1. Compiler Frontend Fundamentals

### 1.1 Books

Only book I referenced was the dragon book (which isnt specific to a transpiler but it illustrates the general compiler infrastructure and the theory behind it very well)

### 1.2 Parsing techniques

**Top Down Operator Precedence** — Vaughan Pratt, 1973 — https://tdop.github.io/
The original Pratt-parsing paper. Melon's `parse_logical_or → parse_logical_and → … → parse_unary → parse_primary` chain is the textbook precedence-climbing variant — Pratt's paper shows where it came from and how to think about extending it.

### 1.3 Diagnostic / error rendering

**Clang's Expressive Diagnostics** — Chris Lattner — https://clang.llvm.org/diagnostics.html
The "underline the bad text with carets" presentation pattern, the color scheme, the fix-it hint format. Melon's renderer borrows the conventions; this is the source.

**rustc_errors crate documentation** — https://rustc-dev-guide.rust-lang.org/diagnostics.html
The Rust compiler's diagnostic infrastructure documented for contributors. 

Contains details on suggestion-engine design —> directly relevant to extending Melon's `nearest_string` suggester (`src/Support/SuggestionEngine.cc`).

### 1.4 IR and pass design

**LLVM IR Reference** — https://llvm.org/docs/LangRef.html
The canonical example of a well-designed, well-documented IR. Melon's `BuildGraph` and `BackendGraph` are far higher-level than LLVM IR, but the discipline of "the IR has a written contract and every pass speaks to it" comes from LLVM.

**Tree-sitter** — https://tree-sitter.github.io/tree-sitter/
Incremental, error-tolerant parsing — relevant if Melon ever grows an LSP. The "concrete syntax tree" model is different from Melon's AST but compatible.

## 2. Build Systems — History and Variants

Reading two or three of these end-to-end is the fastest way to internalise why the build-system design space looks the way it does. Each entry is brief because the official documentation is the primary source.

### 2.1 The originals

**GNU Make Manual** — https://www.gnu.org/software/make/manual/
The granddaddy. Rule-target-dependency triple, recursive expansion, the difference between `=` and `:=`. Every subsequent build system either embraces or rejects Make's choices; understanding the rejection is half the design.

**BSD `make` (pmake)** — https://man.openbsd.org/make.1
Worth reading for the suffix-rule and variable-modifier syntax. Different aesthetics from GNU make.

### 2.2 The executor: Ninja

**Ninja Manual** — https://ninja-build.org/manual.html
Small, complete, free, ~30 pages. Read it cover to cover. The `rule`/`build`/`pool` model, the `deps = gcc` magic for header tracking, the phony rule semantics — every concept Melon's `NinjaBackend.cc` emits is documented here.

**The Performance of Open Source Software / Distributed Builds** — Evan Martin (Ninja's author) — http://aosabook.org/en/posa/ninja.html
The chapter explaining why Ninja exists at all. Useful context for why Melon's NinjaBackend has to flatten so much: Ninja's premise is "all the work happens upstream".

### 2.3 The generator: CMake

**Modern CMake (Effective Modern CMake gist)** — Manuel Binna — https://gist.github.com/mbinna/c61dbb39bca0e4fb7d1f73b0d66a4fd1
The de facto guide. The PUBLIC/PRIVATE/INTERFACE propagation rules, the `target_*` family, alias targets, generator expressions. Every visibility decision Melon makes (`compile_options public`, `aliases [...]`) maps to a section here.

**Mastering CMake** — Ken Martin & Bill Hoffman — ISBN 978-1930934313
The book from the CMake authors. Quirky and not always idiomatic, but the chapters on the CMake language semantics (variable scoping, function vs macro, generator expressions) are the most thorough treatment available.

**CMake's Language Documentation** — https://cmake.org/cmake/help/latest/manual/cmake-language.7.html
The dry official spec. Useful when extending Melon's CMake backend and you need to know what an edge case actually does.

### 2.4 The Rust ecosystem: Cargo

**The Cargo Book** — https://doc.rust-lang.org/cargo/
Cargo's manifest format (`Cargo.toml`) is the canonical example of "the build system is a manifest, not a script". The dependency-resolution semantics (semver, feature flags, dev-dependencies) are well documented and are what Melon would aspire to if `package` ever grew a version field.

### 2.5 The cross-cutting theory

**Build Systems à la Carte** — Andrey Mokhov, Neil Mitchell, Simon Peyton Jones, ICFP 2018 — paper PDF: https://www.microsoft.com/en-us/research/wp-content/uploads/2018/03/build-systems-final.pdf — ACM DL: https://dl.acm.org/doi/10.1145/3236774
The single most important paper on build-system design. Frames every build system as a `(scheduler, rebuilder)` pair: Make is `(topological, dirty-bit)`, Bazel is `(restarting, constructive trace)`, Shake is `(suspending, verifying-traces)`, etc.

Recommended for anyone designing a transpiler that targets multiple backends — it tells you which decisions are *yours* to make and which the chosen backend already constrains.
