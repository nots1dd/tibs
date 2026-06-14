# Melon Language Reference

This document specifies the syntax and semantics of the Melon DSL. It is the contract a Melon source file is held to by the lexer, parser, and semantic analyzer. For the implementation details that enforce this contract, see `Internals.md`.

## 1. Lexical Structure

### 1.1 Encoding and Whitespace

Source files are UTF-8 text. Whitespace (` `, `\t`, `\r`, `\n`) and line comments are not significant beyond token separation. CRLF is normalized to LF.

### 1.2 Comments

```
# line comment
// line comment
```

Both forms run to end of line. Block comments are not supported.

### 1.3 Literals

| Form              | Example         | Type    |
|-------------------|-----------------|---------|
| String            | `"hello"`       | String  |
| Integer           | `42`            | Number  |
| Boolean           | `true`, `false` | Boolean |

String escapes: `\n`, `\t`, `\r`, `\\`, `\"`. Any other escape is rejected (`L003`).

String literals support interpolation. Any `${name}` substring is rendered into the generated CMake as a literal `${name}`; CMake substitutes at configure time. `name` must be a simple identifier (no qualified names, no expressions). Names that do not resolve to a Melon symbol produce a warning, not an error, because they may refer to a CMake variable created inside a `raw` block. Typo suggestions are still surfaced (`S002`).

```
let prefix = "/opt"
include_dirs [ "${prefix}/include" ]
message "configuring with prefix=${prefix}"
```

### 1.4 Identifiers

`[A-Za-z_][A-Za-z0-9_]*`. Identifiers may not consist of underscores alone (`L004`). Keywords may not be used in identifier position (`E014`).

### 1.5 Keywords

```
project   namespace   executable   static_library   shared_library
interface public      private      raw              if          else
option    let         message      include          fetch_content
package   true        false        and              or          not
```

### 1.6 Punctuation and Operators

```
{ } [ ] ( )  ,  :  ::  =
==  !=  <  >  <=  >=
&&  ||  !
```

Stray `&` or `|` are rejected; use `&&`/`||` or `and`/`or`.

## 2. Top-Level Structure

A translation unit is a sequence of top-level statements. The expected shape is one `project` block. Statements outside any project are accepted by the parser but rarely meaningful.

```
project "name" {
    <statements>
}
```

### 2.1 Statement Scope Matrix

| Statement           | Top level | Inside `project`/`namespace` | Inside target body |
|---------------------|:---------:|:----------------------------:|:------------------:|
| `project`           | yes       | no                           | no                 |
| `namespace`         | yes       | yes                          | no                 |
| target declarations | yes       | yes                          | no                 |
| `option`            | yes       | yes                          | no                 |
| `let`               | yes       | yes                          | no                 |
| `message`           | yes       | yes                          | yes                |
| `if` / `else`       | yes       | yes                          | yes                |
| `raw { ... }`       | yes       | yes                          | yes                |
| `include`           | yes       | yes                          | yes                |
| `fetch_content`     | yes       | yes                          | yes                |
| `package`           | yes       | yes                          | no                 |
| property assignment | no        | yes (standards only)         | yes                |

The parser does not currently reject statements based on scope; the semantic and graph passes do that downstream. Authoring outside the table above is undefined.

## 3. Projects and Namespaces

```
project "engine" {
    namespace render {
        static_library "core" { ... }
    }
}
```

A namespace introduces a new lexical scope. Symbols declared inside are addressable from outside via `::`:

```
depends [ render::core ]
```

Duplicate target names in the same scope are an error (`S001`). The same name in two different namespaces is legal.

## 4. Targets

### 4.1 Target Kinds

```
executable      "name" { ... }
static_library  "name" { ... }
shared_library  "name" { ... }
interface       "name" { ... }
```

`interface` declares a CMake `INTERFACE` library: it carries usage requirements but produces no compiled artefact. It cannot accept `sources`.

### 4.2 Target Body

A target body is a sequence of property assignments, plus any of the statement-scope rows from section 2.1 marked "yes" for target.

```
executable "app" {
    sources       [ "src/main.cpp" ]
    include_dirs  public  [ "include" ]
    defines              [ "APP_VERSION=\"1.0\"" ]
    depends              [ core ]
}
```

## 5. Properties

### 5.1 Built-in Properties

| Property            | Element type | Visibility | Scope            | Notes                                                |
|---------------------|--------------|------------|------------------|------------------------------------------------------|
| `sources`           | String[]     | no         | target           | File paths.                                          |
| `include_dirs`      | String[]     | yes        | target           | Directory paths.                                     |
| `defines`           | String[]     | yes        | target           | Preprocessor definitions (`"NAME"` or `"NAME=value"`). |
| `depends`           | Identifier[] | yes        | target           | Names must resolve to target symbols.                |
| `compile_options`   | String[]     | yes        | target           | Raw compiler flags (`"-Wall"`).                      |
| `link`              | String[]     | yes        | target           | Raw library names for `target_link_libraries`.       |
| `aliases`           | String[]     | no         | target (library) | Each becomes `add_library(<alias> ALIAS <target>)`. Suppressed on executables. |
| `cpp_standard`      | Number       | no         | project, target  | Project scope → `set(CMAKE_CXX_STANDARD N)`. Target scope → `set_target_properties(target PROPERTIES CXX_STANDARD N)`. |
| `c_standard`        | Number       | no         | project, target  | Same shape as `cpp_standard` for `C_STANDARD`.       |
| `fortran_standard`  | Number       | no         | project, target  | Same shape for `Fortran_STANDARD`.                   |

Unknown property names produce `S003` with a typo suggestion.

### 5.1.1 Distinction Between `depends` and `link`

Both lower to `target_link_libraries`, but `depends` takes Melon-declared target symbols (validated at sema time, supporting cross-namespace qualified names) while `link` takes raw strings passed straight to CMake (system libraries, imported targets like `fmt::fmt`, or anything CMake's link layer accepts). Use `depends` for Melon-tracked targets and `link` for everything else.

### 5.2 Visibility Modifiers

Visibility appears between the property name and its value:

```
include_dirs public  [ "include" ]
include_dirs private [ "src/internal" ]
defines      interface [ "PUBLIC_API_V2" ]
```

Allowed keywords: `public`, `private`, `interface`. Omitting the keyword uses the property's default visibility (private for the implementation-affecting properties).

### 5.3 Values

A property value is one of:

- a scalar literal (string, integer, boolean),
- an identifier or qualified identifier,
- an array literal `[ e1, e2, ... ]`.

Trailing commas are allowed. Arrays must be homogeneous (`S005`). Arrays may not nest (`S007`).

### 5.4 Glob Patterns in `sources`

Entries in `sources [ ... ]` may use shell-style wildcards. Resolution happens at graph-validation time, *before* any backend runs — every backend sees an identical, expanded list of concrete file paths. No backend emits `file(GLOB)` or wildcard rules of its own.

| Wildcard | Meaning |
|---|---|
| `*` | Any run of characters inside a single path segment. Does not cross `/`. |
| `?` | Exactly one character inside a single path segment. |
| `**` | Zero or more whole path segments. Must be its own segment in the pattern. |

Examples:

```
sources [ "src/*.cc" ]               // src/main.cc, src/utils.cc; not src/foo/bar.cc
sources [ "src/**/*.cc" ]            // every .cc anywhere under src/, recursively
sources [ "test/test_?.cc" ]         // test_a.cc, test_b.cc; not test_long.cc
sources [ "src/main.cc",             // mix literal and pattern entries freely
          "src/codegen/**/*.cpp" ]
```

A pattern that matches zero files produces a Warning-severity `G006 NoGlobMatch` and is dropped from the source list (so the missing entry is not double-counted as a `G003 MissingSourceFile`). Use `--suppress G006` to silence intentional empty matches (e.g. a platform-gated source set on a platform where the directory is absent).

Bracket character classes (`[abc]`) and brace alternation (`{a,b}`) are not supported. Patterns are resolved against the directory holding the `.melon` source file; relative segments are rooted there.

## 6. Variables and Options

```
let  <name> = <expression>
option <name> = <default> ["description"]
```

`let` lowers to a CMake `set(name value)`; `option` lowers to a CMake `option(name "description" ON|OFF)`. The description string is optional but recommended; it surfaces in CMake GUIs. Defaults for `option` must resolve to a boolean.

## 7. Messages

```
message "configuring app"
message build_mode
```

The argument is any expression. Strings emit a literal `message(STATUS "...")`; identifiers emit `message(STATUS "${name}")`-style expansion at the CMake layer (depending on how the value is rendered by the backend).

## 8. Conditionals

```
if <expression> {
    <statements>
} else {
    <statements>
}
```

The `else` branch is optional. The condition is an expression evaluated by CMake's `if()`.

### 8.1 Condition Operators

| Family     | Melon             | Precedence (highest = tightest) |
|------------|-------------------|---------------------------------|
| Atom       | `name`, `"..."`, `42`, `true`, `(expr)`, `ns::name` | 5 |
| Unary      | `!x`, `not x`     | 4                               |
| Comparison | `<`, `>`, `<=`, `>=` | 3                            |
| Equality   | `==`, `!=`        | 2                               |
| AND        | `&&`, `and`       | 1                               |
| OR         | `\|\|`, `or`      | 0                               |

Binary operators are left-associative. Use parentheses to override grouping.

### 8.2 Examples

```
if enable_tests && !enable_examples { ... }

if target_os == "Linux" and max_threads >= 4 { ... }

if (enable_tests or enable_examples) and target_os != "Windows" { ... }
```

The CMake form emitted by the backend is documented in `Internals.md` section 6.

## 9. Includes and Fetched Content

### 9.1 `include`

```
include "cmake/sanitizers.cmake"
```

Emits `include("cmake/sanitizers.cmake")` at the same scope. Useful for stitching a hand-written CMake fragment into a Melon-generated build.

### 9.2 `fetch_content`

```
fetch_content Catch2 {
    url "https://github.com/catchorg/Catch2.git"
    tag "v3.8.1"
}
```

Recognized keys (Melon → CMake):

| Melon                          | CMake               |
|--------------------------------|---------------------|
| `url`, `git`, `repository`     | `GIT_REPOSITORY`    |
| `tag`, `branch`, `ref`, `commit` | `GIT_TAG`         |
| `hash`                         | `URL_HASH`          |

Unrecognized keys are passed through with their name uppercased (e.g. `subdir "foo"` becomes `SUBDIR "foo"`). This is intentional escape valve, not contract; rely on it sparingly.

### 9.3 `package`

```
package "fmt"
package "Boost"
```

Lowers to a `find_package(<name> REQUIRED)` call. The current syntax has no spelling for optional packages, version constraints, or component lists; those will land as a future block-form (`package "Boost" { components [ ... ] }`) without breaking the simple form. Use `raw { find_package(...) }` until then.

## 10. Raw Blocks

A raw block is verbatim CMake escaped from the rest of the language. Use it for constructs Melon does not yet model.

```
raw {
    if(NOT CMAKE_BUILD_TYPE)
        set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
    endif()
}
```

### 10.1 Raw-Block Directives

Inside a raw block, lines beginning with `@` are preprocessor directives consumed at lower-time, not emitted:

| Directive               | Effect                                                                 |
|-------------------------|------------------------------------------------------------------------|
| `@WS:N`                 | Strip leading whitespace from every subsequent line; prepend N spaces. |
| `@WS:off`               | Clear an active `@WS:N`.                                               |
| `@FORMAT:on` / `@FORMAT:off` | Emit `# cmake-format: on` / `# cmake-format: off` sentinels.     |
| `@LINT:disable <rule>`  | Emit `# cmake-lint: disable=<rule>`.                                   |

Unknown directives raise `P001` with a typo suggestion. Malformed arguments raise `P002`. A directive that has no effect (e.g. `@WS:N` superseded before any code line) raises `P003` as a warning.

## 11. Diagnostics

Every diagnostic carries a stable code, a primary span (the offending text), optional secondary spans, optional notes, and an optional help line. Code prefixes:

| Prefix | Origin               |
|--------|----------------------|
| `L`    | Lexer                |
| `E`    | Parser               |
| `S`    | Semantic analysis    |
| `G`    | Graph validation     |
| `B`    | Backend validation   |
| `P`    | Raw-block preprocessor |

The full code list (with descriptions) lives in `include/Melon/Diagnostics/ErrorCodes.hpp`. Several diagnostics include Levenshtein-based typo suggestions: `S002`, `S003`, `S008`, `S009`, `P001`.

`S002` (unresolved identifier) is emitted at **Warning** severity unless an exact-name target exists elsewhere in the project, in which case it is upgraded to **Error** with a qualified-name fix-it. Warnings print but do not halt the pipeline; this lets references to CMake variables created inside raw blocks (e.g. `${CMAKE_BUILD_TYPE}`, bare `MELON_SANITIZER_FLAGS`) pass through without requiring shim declarations. Typo hints still surface in both severities.

`B003` (unsupported backend feature) is emitted by backends — currently only the Ninja backend — when they encounter a Melon construct they cannot express. The diagnostic points at the source span, the help line suggests using `--name cmake`, and the build proceeds with an inline `# skipped` comment in the generated file. `--Werror` upgrades these to errors.

### 11.1 Diagnostic Control Flags

The diagnostic stream is filtered before rendering. Every CLI command honours these global flags:

| Flag | Effect |
|---|---|
| `--suppress CODE` (alias `-W CODE`) | Silence every diagnostic with this code. Repeat for multiple codes. Codes are case-insensitive. |
| `--Werror` / `--warnings-as-errors` | Upgrade Warning to Error. Exit code flips from 0 to 1 if any warning survives the filter. |
| `--no-warnings` | Hide every Warning. Errors and notes still print. |
| `--no-notes` | Hide every Note. Errors and warnings still print. |

Code suppression wins over `--Werror`: `--Werror --suppress S002` does not upgrade S002, it drops it entirely.

### 11.2 `melon explain CODE`

```
$ melon explain S002
[S002] unresolved identifier

identifier could not be resolved
```

Prints the title and one-line description for a code. Use this when a diagnostic surfaces a code you do not recognise — the output points you at the right section of this document and `include/Melon/Diagnostics/ErrorCodes.hpp`.

## 12. Backends

Melon currently supports two backends, selected via `--name`:

| Backend | Output | When to use |
|---|---|---|
| `cmake` (default) | `CMakeLists.txt` | Whenever you want full Melon semantics. Everything in this document maps to something. |
| `ninja` | `build.ninja` | Direct executor output. Accepts a strict subset — sources, include_dirs, defines, compile_options, link, depends, aliases, and standards. Everything else (`option`, `let`, `message`, `if`, `raw`, `fetch_content`, `package`, conditional target properties) emits a `# skipped` comment in the output. Best for projects whose flags and dependencies are static. |

The implementation details of each backend, including the CMake `if()` mapping table and the Ninja propagation/skip rules, live in `Internals.md` §6.3 (CMake) and §6.5 (Ninja). For the architectural framing (validation-then-emit split, the subset model, how to add a backend), see `Backends.md`.

## 13. Determinism

The same source file always produces the same generated CMake, modulo the timestamp header. Maps are sorted, iteration order is stable, and the graph normalization pass canonicalizes paths and orders dependencies. Do not rely on iteration ordering of unordered containers in tests; rely on the rendered output.

## 14. What Melon Is Not

- Not Turing-complete. There is no loop construct, no function definition, no arithmetic in expressions outside conditions.
- Not a package manager. `fetch_content` is a thin shim over CMake's `FetchContent_Declare`; there is no resolver, no lockfile.
- Not a CMake replacement. Anything Melon cannot express belongs in a `raw` block. The escape hatch is the design, not a workaround.

For the 3rd bullet point, take the example of the CMake syntax `enable_testing()`. If we were to directly conform melon syntax to mirror cmake, then it is obvious that we are not building a **modular** backend emitting infrastructure anymore, but rather a simpler syntax catered for cmake only. Hence, not all features and semantics of all backends can be emitted through melon. The raw block is supposed to provide us a way to write it in the a melon file explicitly (that allows for easier code reviews and revisions) while allowing for any backend specific syntax to "exist" in the DSL.

You may ask then why are some elements of melon eerily similar to cmake (like `fetch_content`, `message`, etc.) and the explanation for that boils down to 2 simple reasons:

1. The above syntax though similar to CMake, abides by my vision for the DSL syntax (declarative and clear).
2. It conveys the fact that we can write near identical CMake code (but much cleaner) in the DSL (once a person familiar with CMake reads melon, their mind should be blown)

> [!NOTE]
> 
> Of course I intend to write backend emitters for other build system languages, but
> as such CMake is the primary emitter and all my findings and justifications rely
> solely on it for now.
>
