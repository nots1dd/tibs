# Melon Language Reference

This document specifies the syntax and semantics of the Melon DSL. It is
the contract a Melon source file is held to by the lexer, parser, semantic
analyzer, and configure step. For the implementation details that enforce
this contract, see `Internals.md`. The design rationale and the migration
table from the retired v1 language live in `Spec-v2.md`.

The model in one paragraph (v2, now simply the Melon standard):

> **Melon is the configure step.** Options, variables, conditions, host and
> compiler facts, feature checks, dependency discovery, and fetches are all
> evaluated by the transpiler at transpile time. What reaches a backend is a
> flat, concrete build graph — no control flow, no variables, no unresolved
> names — so the same source emits idiomatic CMake or a directly executable
> Ninja file.

## 1. Lexical Structure

### 1.1 Encoding and whitespace

Source files are UTF-8 text. Whitespace and line comments are not
significant beyond token separation. CRLF is normalized to LF.

### 1.2 Comments

```
# line comment
// line comment
```

Both forms run to end of line. Block comments are not supported.

### 1.3 Literals

| Form    | Example           | Type    |
|---------|-------------------|---------|
| String  | `"hello"`         | String  |
| Integer | `42`              | Number  |
| Boolean | `true`, `false`   | Boolean |
| Array   | `["a", "b"]`      | Array   |

String escapes: `\n`, `\t`, `\r`, `\\`, `\"`, `\$` (a literal `$`; use `\${`
for a literal `${`). Any other escape is rejected (`L003`).

Arrays are homogeneous (`S005`), may not nest (`S007`), and allow a trailing
comma. Two relaxations exist: `deps` arrays mix identifiers and strings, and
string arrays accept array-valued elements (a `let` variable holding a list,
or `<gen>.outputs`) which splice at evaluation.

### 1.4 Interpolation

String literals support `${path}` interpolation, resolved at transpile time
against Melon symbols only:

```
let prefix = "/opt"
include_dirs [ "${prefix}/include" ]
message "configuring ${project.name} ${project.version}"
```

A path is a dotted name with an optional index: `${name}`, `${host.os}`,
`${project.version}`, `${catch2.found}`, `${parser.outputs[0]}`. Resolution
rules:

- Bare names resolve to `option`/`let` values.
- Dotted forms resolve to the attribute namespaces (`host`, `compiler`,
  `project`), a dependency's `.found`, or a generate block's `.outputs`.
- Values render to text: strings verbatim, booleans `true`/`false`, numbers
  decimal, arrays space-joined (an index selects one element).
- Unresolved paths are hard errors (`S002`). There is no pass-through to
  backend variables — write those in a `raw` block.

### 1.5 Identifiers

`[A-Za-z_][A-Za-z0-9_]*`. Identifiers may not consist of underscores alone
(`L004`). Keywords may not be used in identifier position (`E014`). Target
names are globally unique across the project and all `subdir` files; there
are no namespaces and no `::` qualification in Melon.

### 1.6 Keywords

```
project    executable  static_library  shared_library  interface
public     private     raw             if              else
option     let         message         dependency      check
generate   test        subdir          install_headers install_data
true       false       and             or              not
```

### 1.7 Punctuation and operators

```
{ } [ ] ( ) , : = . +
== != < > <= >= && || !
```

`+` concatenates two arrays or two strings at transpile time. Stray `&` or
`|` are rejected; use `&&`/`||` or `and`/`or`.

## 2. File Structure and Subdirectories

A root `.melon` file contains exactly one `project` block and nothing else
(`S021`). The conventional filename is `melon.build`.

```
project "name" {
    <statements>
}
```

`subdir "tests"` executes `tests/melon.build` at that point:

- The child file is parsed with the same symbol table and configuration;
  options and `let` variables flow downward.
- Child files contain no `project` block (`S021`).
- Relative paths in the child re-root to the child's directory.
- The result is one flat build graph — one output file per backend.

Discovery is unconditional: every `subdir` statement found in the source is
loaded at parse time, even inside a conditional whose branch is not taken.

## 3. Project Properties

| Property | Type | Notes |
|---|---|---|
| `version` | String | Exposed as `project.version`. |
| `languages` | Identifier[] | Subset of `c`, `cpp`, `fortran`. Selects toolchains for checks and backend rules. Must appear unconditionally in the project block. |
| `c_std` / `cpp_std` / `fortran_std` | Number | Project-wide default; per-target override. |
| `pic` | Boolean | Project-wide default position-independent code (non-interface targets). |

## 4. Options

```
option asan   : bool   = true  "Enable AddressSanitizer"
option mode   : choice ["debug", "release"] = "debug"
option jobs   : int    = 8
option prefix : string = "/usr/local"
```

- The default must be a literal matching the declared type (`S012`); a
  `choice` default must be one of the listed values (`S013`).
- The description string is optional and recommended.
- Overrides come from the CLI: `melon backend file.melon -Dasan=false
  -Dmode=release`. Overrides are type-checked (`C003`); naming an
  undeclared option is an error (`C002`).

## 5. Variables

```
let warnings = ["-Wall", "-Wextra"]
let strict   = warnings + ["-Wpedantic"]
```

`let` declares a transpile-time constant, never emitted to any backend.
Evaluation is top-down: a name is visible only after its declaration (`C004`
on use-before-declaration), and redeclaration is an error (`S011`). A `let`
inside a taken conditional branch is visible from that point on.

## 6. Expressions and Conditions

### 6.1 Operators

| Family | Melon | Precedence (tightest last) |
|---|---|---|
| OR | `\|\|`, `or` | 0 |
| AND | `&&`, `and` | 1 |
| Equality | `==`, `!=` | 2 |
| Comparison | `<`, `>`, `<=`, `>=` | 3 |
| Concat | `+` | 4 |
| Unary | `!x`, `not x` | 5 |
| Atom | literals, `name`, `a.b`, `check ...`, `(expr)`, `[...]` | 6 |

Binary operators are left-associative.

### 6.2 Typing and truthiness

- `==`/`!=` compare numbers numerically, strings and booleans by value.
  Cross-type comparison is an error (`S015`).
- `<`/`>`/`<=`/`>=` apply to numbers, and to version-shaped strings
  (`\d+(\.\d+)*`), which compare component-wise (`S015` otherwise).
- `and`/`or`/`not` require boolean operands (`S019`).
- In condition position (the operand of `if`), non-boolean values use
  truthiness: empty string/array and `0` are false.

### 6.3 Attributes

| Attribute | Type | Meaning |
|---|---|---|
| `project.name` / `project.version` | String | Project metadata. |
| `host.os` | String | `linux`, `macos`, `windows`. Override: `--host-os`. |
| `host.arch` | String | `x86_64`, `arm64`, ... Override: `--host-arch`. |
| `compiler.id` | String | `gcc`, `clang`, `apple-clang`, `msvc`, `unknown`. |
| `compiler.version` | String | Detected version. Override compiler: `--compiler`. |
| `<dep>.found` | Boolean | Whether the dependency was located (§8). |
| `<gen>.outputs` | String[] | Output paths of a `generate` block (§9). |

Anything else is `S016`.

### 6.4 Feature checks

```
if check has_header "unistd.h" {
    defines private ["HAVE_UNISTD_H"]
}
let have_sse = check has_flag "-msse4.2"
```

Check kinds: `has_header`, `has_function`, `has_flag` (`S017` on unknown
kinds; the argument must be a string). The transpiler compiles a probe
snippet with the project's toolchain and caches the result; a failed probe
is `false`, never an error. If no usable compiler is found, checks evaluate
to `false` with a single `C001` warning.

### 6.5 Conditionals

```
if asan and not tsan {
    ...
} else {
    ...
}
```

The condition is evaluated at transpile time; only the taken branch lowers.
Conditionals may appear anywhere statements or target properties may appear.

## 7. Targets

```
executable "app" { ... }
static_library "core" { ... }
shared_library "plugin" { ... }
interface "sanitizers" { ... }
```

`interface` declares usage requirements with no compiled artifact; it
rejects `sources` (`S018`). Duplicate target names are `S001`.

### 7.1 Target properties

| Property | Element type | Visibility | Notes |
|---|---|---|---|
| `sources` | String[] (globs ok) | no | Files; expanded at transpile time. May splice `<gen>.outputs`. |
| `include_dirs` | String[] | yes | |
| `defines` | String[] | yes | `"NAME"` or `"NAME=value"`. |
| `compile_options` | String[] | yes | |
| `link_options` | String[] | yes | Raw linker flags. |
| `deps` | mixed | yes | Identifiers name targets or dependencies; strings are raw system libraries (`"m"`, `"Catch2::Catch2"`). |
| `aliases` | String[] | no | Alternate names for libraries (dropped on executables by the CMake backend). |
| `c_std` / `cpp_std` / `fortran_std` | Number | no | Overrides the project default. |
| `pic` | Boolean | no | Overrides the project default. |
| `output_name` | String | no | Basename of the produced artifact. |
| `install` | Boolean | no | Emit install rules for this artifact (§10). |

Unknown properties produce `S003` with a typo suggestion; a property used in
the wrong scope is rejected the same way. Visibility defaults to `private`;
a visibility modifier on a property that does not support it is `S004`.

### 7.2 Globs in `sources`

`*` matches within a path segment, `?` one character, `**` zero or more
whole segments (recursive). Globs expand at transpile time against the
directory holding the declaring `.melon` file. Zero-match patterns warn
(`G006`) and are dropped.

## 8. Dependencies

```
dependency "nlohmann_json"                               # system, required
dependency "boost" {
    version    ">=1.80"
    components ["filesystem", "system"]
    links      ["Boost::filesystem", "Boost::system"]
    required   false
}
dependency "catch2" {
    fetch {
        git "https://github.com/catchorg/Catch2.git"
        tag  "v3.8.1"
    }
    links ["Catch2::Catch2WithMain"]
}
```

A `dependency` declares an external dependency and binds its lowercased name
as a symbol usable in `deps` and as `<name>.found`.

- **System** dependencies are probed at transpile time via `pkg-config`
  (exists, modversion, cflags, libs). The CMake backend additionally emits
  `find_package(<package> [version] [REQUIRED] [COMPONENTS ...])` and links
  the `links` names (default `<name>::<name>`). The Ninja backend bakes the
  probed flags into consumers; a missing *required* dependency is an error
  there (`B005`) because Ninja has no discovery of its own.
- **Fetched** dependencies are cloned at transpile time into
  `.melon/deps/<name>` (`git clone --depth 1 --branch <tag>`; failures are
  `G008`; `url`/`hash` archive fetch is reserved). The CMake backend emits
  `add_subdirectory` for the fetched tree. The Ninja backend can only fold
  fetched projects that ship their own `melon.build` (`B003` otherwise).
- `version` constraints (`>=`, `<=`, `==`, `>`, `<`) are checked against the
  probed version when one is found (`G009` for required mismatches; optional
  mismatches mark the dependency not-found).

## 9. Generated Sources

```
generate parser {
    inputs  ["src/grammar.y"]
    outputs ["parser.tab.cc", "parser.tab.hh"]
    command "bison -d ${inputs} -o ${outputs[0]} --defines=${outputs[1]}"
}

executable "app" {
    sources ["src/main.cc"] + parser.outputs
}
```

A `generate` block declares a command edge: concrete inputs, outputs
relative to the build directory, and a command string with `${inputs}` /
`${outputs}` / `${outputs[N]}` interpolation. The name binds a symbol;
`<name>.outputs` splices into `sources` and wires the ordering edge. A block
requires `outputs` and `command` (`E004`).

## 10. Tests and Install

```
test "lexer" {
    run     lexer_tests
    args    ["--verbose"]
    timeout 30
}
```

`run` names an executable target (`S006` otherwise); `args` and `timeout`
(seconds) are optional. Registering any test enables the backend's test
infrastructure (CTest, a `test` phony).

```
executable "melon" { install true }
install_headers ["include/melon"]
install_data ["docs/melon.1"] dir "share/man/man1"
```

- `install true` installs the artifact to the default location (`bin` for
  executables, `lib` for libraries).
- `install_headers` installs files or directories (structure preserved) to
  the include root.
- `install_data` installs files; `dir` is required (`E027`) and interpreted
  relative to the install prefix.
- Install files must exist at transpile time (`G003`).

## 11. Raw Blocks

```
raw cmake {
    # cmake-format: off
    include(CPack)
}

raw ninja {
    pool link_pool
      depth = 2
}
```

- The backend tag is mandatory (`E020`). A block is emitted only when the
  selected backend matches the tag; other tags are silently ignored — that
  is the documented semantics, not a warning.
- The emitter strips the block's common leading indentation. There are no
  `@`-directives of any kind (the v1 raw preprocessor and its `P`-codes are
  gone); formatter pragmas are ordinary backend comments — write them
  literally.

## 12. Messages

```
message "configuring ${project.name} ${project.version}"
```

Evaluated and printed by the transpiler (stderr) at transpile time. Never
emitted to the backend.

## 13. Diagnostics

Every diagnostic carries a stable code, a primary span, optional secondary
spans, notes, help, and fix-its. Code prefixes:

| Prefix | Origin |
|---|---|
| `L` | Lexer |
| `E` | Parser |
| `S` | Semantic analysis |
| `C` | Configure step (evaluation and probing) |
| `G` | Graph validation |
| `B` | Backend validation |

Notable: `S002` (unresolved identifier / interpolation) is always an
Error — there is no backend-variable passthrough. Retired: `S008`–`S010`
(namespaces), all `P` codes (raw directives), `G007`.

New codes: `S012` option type mismatch, `S013` invalid choice default,
`S014` invalid `+` operands, `S015` comparison type mismatch, `S016` unknown
attribute, `S017` unknown check kind, `S018` sources on an interface target,
`S019` invalid expression type, `S021` project file structure, `C001`
toolchain unavailable, `C002` unknown option override, `C003` option
override type mismatch, `C004` value used before declaration, `G008` fetch
failed, `G009` dependency version mismatch, `G010` subdir not found, `G011`
subdir cycle, `B005` dependency unavailable.

The control flags (`--suppress CODE`, `--Werror`, `--no-warnings`,
`--no-notes`) and `melon explain CODE` are unchanged.

## 14. CLI Reference

```
melon backend <file> [--name cmake|ninja] [-o output]
                 [-Dname=value]... [--compiler <id-or-path>]
                 [--host-os <os>] [--host-arch <arch>]
melon graph <file> [-D...] [--compiler ...] [--host-os ...] [--host-arch ...]
```

`-D` overrides a declared option (type-checked). `--compiler` selects the
toolchain used for feature checks and `compiler.*` facts (default: `$CXX`,
then `c++`). `--host-os` / `--host-arch` override host detection for cross
builds. The inspection subcommands (`lex`, `parse`, `ast`, `ast-json`,
`sema`, `graph`, `explain`) are unchanged.

## 15. What Melon Is Not

- **Not Turing-complete.** No loops, no functions, no mutation; expressions
  are constant-folded at transpile time.
- **Not a package manager.** `dependency { fetch }` is declarative source
  acquisition; resolution and versioning policy belong to `tibs`.
- **Not a CMake replacement.** Anything Melon does not model belongs in a
  tagged `raw` block. The escape hatch is a design feature.
