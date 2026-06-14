# Further Reading

A curated reference list for understanding the techniques Melon uses and the design space it lives in. Every entry has a one-line tag explaining its specific relevance to *this* codebase rather than to compilers in general. Organised by what part of Melon's pipeline it speaks to.

The recommendations are biased toward sources that are technical, free, and concrete. Books are noted when their content is not freely available online; otherwise the link is the primary source.

## 1. Compiler Frontend Fundamentals

### 1.1 Books

**Crafting Interpreters** — Robert Nystrom — https://craftinginterpreters.com/
Free, online, end-to-end implementation of two interpreters. The two parser chapters that map directly onto Melon's `Parser.cc` are **Ch. 6 "Parsing Expressions"** (https://craftinginterpreters.com/parsing-expressions.html — recursive descent with panic-mode error recovery, exactly the synchronize-on-error pattern Melon uses) and **Ch. 17 "Compiling Expressions"** (https://craftinginterpreters.com/compiling-expressions.html — Pratt's top-down operator-precedence parser, which is the algorithm behind Melon's `parse_logical_or → parse_logical_and → … → parse_unary` chain). Read this if you read nothing else.

**Compilers: Principles, Techniques, and Tools** — Aho, Lam, Sethi, Ullman (the "Dragon Book") — ISBN 978-0321486813
Canonical for theoretical grounding: regular languages, LL/LR parsing tables, type systems, dataflow analysis. Heavier on parsing theory than Melon needs (we are hand-written recursive-descent), but the type-system and symbol-table chapters are useful when extending the sema layer.

**Engineering a Compiler** — Cooper & Torczon — ISBN 978-0128154120
Closer to practical implementation than the Dragon Book. The chapters on lexer construction (DFA → table), parser error recovery, and IR design map directly onto Melon's pipeline split. Less LR-oriented than Aho et al.

**Modern Compiler Implementation in ML / Java / C** — Andrew Appel — multiple ISBNs
The "Tiger" compiler. Smaller in scope than the Dragon Book and shows a working compiler end-to-end. The AST and visitor-pattern chapters are particularly clean.

### 1.2 Parsing techniques

**Top Down Operator Precedence** — Vaughan Pratt, 1973 — https://tdop.github.io/
The original Pratt-parsing paper. Melon's `parse_logical_or → parse_logical_and → … → parse_unary → parse_primary` chain is the textbook precedence-climbing variant — Pratt's paper shows where it came from and how to think about extending it.

**Simple but Powerful Pratt Parsing** — Alex Kladov (matklad) — https://matklad.github.io/2020/04/13/simple-but-powerful-pratt-parsing.html
Modern, accessible re-derivation of Pratt parsing with binding-power tables. If `parse_logical_or` ever needs to handle a new operator family (postfix, ternary), this is the cleanest mental model.

**Resilient LL Parsing Tutorial** — Alex Kladov — https://matklad.github.io/2023/05/21/resilient-ll-parsing-tutorial.html
How rust-analyzer recovers from syntax errors without cascading. Melon's `synchronize()` + `m_panic_mode` is a simpler version of the same idea; the post explains the failure modes and how to harden them. Full source: https://github.com/matklad/resilient-ll-parsing. The 2025 follow-up **Parsing Advances** (https://matklad.github.io/2025/12/28/parsing-advances.html) introduces the "fuel" technique that prevents the parser from looping when a recovery point fails to consume — directly applicable if `Parser.cc`'s recovery ever has to handle a new construct that can match the empty string.

**Modern Parser Generator** — Alex Kladov — https://matklad.github.io/2018/06/06/modern-parser-generator.html
Why hand-written parsers beat generators for production compilers. Validation of Melon's choice to keep `Parser.cc` hand-rolled.

### 1.3 Diagnostic / error rendering

**Compiler Errors for Humans** — Jonathan Turner / Niko Matsakis (Rust diagnostic project) — https://blog.rust-lang.org/2016/08/10/Shape-of-errors-to-come.html
The original blog post on Rust's diagnostic redesign. Span-based labels, primary/secondary distinction, fix-its — every shape Melon's `Diagnostic` struct carries. Read alongside Melon's `src/Diagnostics/DiagnosticRenderer.cc`.

**Clang's Expressive Diagnostics** — Chris Lattner — https://clang.llvm.org/diagnostics.html
The "underline the bad text with carets" presentation pattern, the color scheme, the fix-it hint format. Melon's renderer borrows the conventions; this is the source.

**rustc_errors crate documentation** — https://rustc-dev-guide.rust-lang.org/diagnostics.html
The Rust compiler's diagnostic infrastructure documented for contributors. Heavy detail on suggestion-engine design — directly relevant to extending Melon's `nearest_string` suggester (`src/Support/SuggestionEngine.cc`).

### 1.4 IR and pass design

**LLVM IR Reference** — https://llvm.org/docs/LangRef.html
The canonical example of a well-designed, well-documented IR. Melon's `BuildGraph` and `BackendGraph` are far higher-level than LLVM IR, but the discipline of "the IR has a written contract and every pass speaks to it" comes from LLVM.

**Tree-sitter** — https://tree-sitter.github.io/tree-sitter/
Incremental, error-tolerant parsing — relevant if Melon ever grows an LSP. The "concrete syntax tree" model is different from Melon's AST but compatible.

**Salsa (Rust crate)** — https://salsa-rs.github.io/salsa/
Demand-driven incremental computation framework powering rust-analyzer. If Melon's pipeline ever needs to be "re-run only the affected stage when one source file changes", Salsa is the canonical answer.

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

### 2.4 The hermetic family: Bazel, Buck2

**Bazel Build Encyclopedia** — https://bazel.build/reference/be/overview
Canonical reference for Bazel's rule library. Read the `cc_library` / `cc_binary` / `select` chapters — the closest existing analogue to Melon's `executable` / `static_library` / `if`. Hermetic-build mental model is the inverse of CMake.

**Starlark Language Spec** — https://github.com/bazelbuild/starlark/blob/master/spec.md
Bazel's BUILD-file language. A deliberately constrained Python subset (no recursion, no while loops, no `import`) — the canonical example of a build DSL that picked "declarative but Turing-incomplete". Compare Melon's stance (also declarative; not even loops).

**Buck2 Documentation** — https://buck2.build/
Meta's rewrite of Buck, also Starlark-based. The "providers" and "rule transitions" model is sophisticated; the user-facing manifest format is close to Starlark/Bazel.

**Software Engineering at Google, Ch. 18-23** — Wright, Winters, Manshreck (eds) — O'Reilly, 2020
The build-system chapters of the Google SWE book are the most accessible explanation of why Bazel chose hermeticity and remote execution. Useful context even if Melon never aspires to that scale.

### 2.5 The opinionated declarative: Meson

**Meson Build System Documentation** — https://mesonbuild.com/
Single best example of "Melon-shaped". Declarative DSL → backend (typically Ninja) generator. Reading Meson's spec then Melon's `Language.md` shows where the two converge and diverge. Meson's `dependency()` and `find_program()` semantics are the most polished answer to "how do you do dependency discovery without going full Bazel".

**Designing a Build System Language** — Jussi Pakkanen (Meson author) — https://nibblestew.blogspot.com/2017/08/the-meson-build-systems-development.html
Honest retrospective on the design choices. Useful when Melon hits a similar decision point.

### 2.6 The Rust ecosystem: Cargo

**The Cargo Book** — https://doc.rust-lang.org/cargo/
Cargo's manifest format (`Cargo.toml`) is the canonical example of "the build system is a manifest, not a script". The dependency-resolution semantics (semver, feature flags, dev-dependencies) are well documented and are what Melon would aspire to if `package` ever grew a version field.

**The Rust Edition Guide** — https://doc.rust-lang.org/edition-guide/
Worth a skim for the "how do you evolve a build-system language over time" question. Editions let Cargo's input language change without breaking older crates — a model Melon could borrow if the DSL ever gets backwards-incompatible changes.

### 2.7 The unusual

**Tup** — http://gittup.org/tup/
Build system that detects file accesses with FUSE and computes the dependency graph automatically. A radical alternative to "declare your dependencies"; useful as a reference point when evaluating Melon's "the user lists every source" stance.

**redo (DJB's design, Apenwarr's implementation)** — https://redo.readthedocs.io/
Recursive build system based on a different mental model: each target is a script. Worth reading the design rationale for the contrast.

**xmake** — https://xmake.io/
Lua-based build system. Closer to imperative than Melon but with similar target/source primitives.

### 2.8 The cross-cutting theory

**Build Systems à la Carte** — Andrey Mokhov, Neil Mitchell, Simon Peyton Jones, ICFP 2018 — paper PDF: https://www.microsoft.com/en-us/research/wp-content/uploads/2018/03/build-systems-final.pdf — ACM DL: https://dl.acm.org/doi/10.1145/3236774
The single most important paper on build-system design. Frames every build system as a `(scheduler, rebuilder)` pair: Make is `(topological, dirty-bit)`, Bazel is `(restarting, constructive trace)`, Shake is `(suspending, verifying-traces)`, etc. Reading this paper changes how you look at any build system you encounter for the rest of your career. Required for anyone designing a transpiler that targets multiple backends — it tells you which decisions are *yours* to make and which the chosen backend already constrains.

**Build Systems à la Carte: Theory and Practice** — same authors, JFP 30 (2020) — https://www.cambridge.org/core/journals/journal-of-functional-programming/article/build-systems-a-la-carte-theory-and-practice/097CE52C750E69BD16B78C318754C7A4
Extended journal version. The minimality / early-cutoff / monotonicity properties give you a precise vocabulary for what "good enough" means when designing the incremental story Melon does not yet have. Companion blog summary by Mokhov: https://blogs.ncl.ac.uk/andreymokhov/build-systems-a-la-carte/

## 3. DSL Design

### 3.1 General DSL design

**Domain-Specific Languages** — Martin Fowler — ISBN 978-0321712943
The canonical book. The "internal vs external DSL" distinction, the "command-query separation" advice — all relevant to Melon's choice to be an external DSL.

**Notation as a Tool of Thought** — Kenneth Iverson — https://www.jsoftware.com/papers/tot.htm
APL retrospective. Foundational reading for thinking about how a notation shapes what users can express. Useful as a sanity-check when adding new syntax to Melon: does the addition *enable* a new thought or just save a few keystrokes?

### 3.2 Specifically applicable patterns

**Pratt Parsing in a Real Language: Crystal's Parser** — https://crystal-lang.org/reference/syntax_and_semantics/operators.html
Crystal's operator precedence table. A worked example of how to document precedence levels for users; useful template for Melon's `Language.md §8.1`.

**Why I Wrote a Build System Like This** — Dolan/Madhavapeddy on Dune (OCaml) — https://dune.build/
Smaller, opinionated build DSL with similar shape to Melon. The S-expression syntax versus Melon's brace syntax is the most visible difference; the conceptual model (targets, rules, libraries) is nearly identical.

## 4. Pattern Matching, Globs, and File-System Search

### 4.1 Globs and regex translation

**POSIX.1-2017, `fnmatch(3)`** — https://pubs.opengroup.org/onlinepubs/9699919799/functions/fnmatch.html
The canonical glob-matching semantics. `*`, `?`, `[…]`, `[!…]`, the escape rules. Melon's `Glob.cc` implements a subset of this; the POSIX spec is the reference if we ever extend it.

**git's pathspec** — https://git-scm.com/docs/gitglossary#Documentation/gitglossary.txt-aiddefpathspecapathspec
Git's extended glob syntax. `**` for recursive matching (which Melon adopted), `!` for negation (which Melon does not). Worth reading before extending Melon's pattern engine.

**The Glob Crate (Rust)** — https://docs.rs/glob/latest/glob/
Clean, well-documented implementation of POSIX globs in Rust. Compare its segment-by-segment matching to Melon's `src/Support/Glob.cc` — similar algorithm.

### 4.2 Regex engine internals (for future Melon work)

**Regular Expression Matching Can Be Simple And Fast** — Russ Cox — https://swtch.com/~rsc/regexp/regexp1.html
The classic article on Thompson NFA vs backtracking. Melon currently uses `std::regex` for glob-to-regex translation, which is backtracking and slow on adversarial input. If pattern matching ever becomes a hot path, RE2's approach is the answer.

**RE2: a principled approach to regular expression matching** — Russ Cox — https://github.com/google/re2/wiki/Syntax
RE2's syntax and design notes. Worth bookmarking even if not adopted.

## 5. Visitor Pattern and Pass Infrastructure

**Design Patterns: Elements of Reusable Object-Oriented Software** — Gamma, Helm, Johnson, Vlissides ("Gang of Four") — ISBN 978-0201633610
Source of the Visitor pattern (Chapter 5). Melon's `ASTVisitor` / `RecursiveASTVisitor` is exactly this. The book also covers the Composite pattern (which the AST itself is) and Strategy (which the per-backend `emit()` selection mirrors).

**LLVM's Pass Manager Documentation** — https://llvm.org/docs/WritingAnLLVMPass.html
LLVM's pass model — analyses, transforms, the dependency-tracking. Heavier than Melon's `SemanticPassManager` / `GraphValidationManager` need, but the discipline of "each pass declares what it reads and writes" is worth absorbing if Melon ever grows incremental compilation.

**Clang's RecursiveASTVisitor** — https://clang.llvm.org/docs/RAVFrontendAction.html
The C++ reference implementation of a visiting pattern. Reading Clang's class is fast (the API is well-documented) and Melon's `RecursiveASTVisitor.hpp` borrows the shape.

## 6. Adjacent / Practical

**The Linux Programming Interface** — Michael Kerrisk — ISBN 978-1593272203
Reference for the system-call surface Melon touches. Specifically the chapters on `/proc/self/status` parsing (relevant to `PipelineProfiler::current_rss_bytes`), `getrusage` (relevant to `peak_rss_bytes`), and `getcwd` / `realpath` (relevant to `GraphNormalizationPass`).

**Computer Systems: A Programmer's Perspective** — Bryant & O'Hallaron — ISBN 978-0134092669
Reference for the model behind RSS, page caching, virtual memory — useful context for understanding *what* `--profile` is actually measuring.

**Filesystem Hierarchy Standard** — https://refspecs.linuxfoundation.org/FHS_3.0/fhs/index.html
Useful when extending Melon to emit install rules: where `bin`, `lib`, `share`, `man` are supposed to land.

## 7. Reading Order

For someone starting from "I want to understand transpilers like Melon": read **Crafting Interpreters**'s parser chapters, then matklad's three Kladov blog posts, then **Build Systems à la Carte**, then the **Ninja Manual** end-to-end. That covers ~80% of the conceptual ground in under a week of evenings.

For someone wanting to extend Melon specifically: pair each Melon source file with the matching reference here. `Parser.cc` ↔ Crafting Interpreters' Pratt chapter and Kladov's resilient-parsing post. `DiagnosticRenderer.cc` ↔ the Rust diagnostic blog post and ariadne. `NinjaBackend.cc` ↔ the Ninja Manual. `CMakeBackend.cc` ↔ Modern CMake. `Glob.cc` ↔ POSIX fnmatch + the Rust glob crate. Reading each pair in one sitting tends to surface improvements faster than reading either half alone.
