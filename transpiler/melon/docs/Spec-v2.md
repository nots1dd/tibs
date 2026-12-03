# Melon Language Specification

> This is the design document for the current Melon model — developed as
> "v2", now simply the Melon standard. The living, implementation-accurate
> reference is `Language.md`; this file additionally carries the design
> rationale and the migration table from the retired v1 language.

This document is the normative contract for the Melon DSL. It
replaces the original (v1) language. The guiding principle:

> **Melon is the configure step.** A `.melon` file is a declarative build
> description plus a configuration. The transpiler evaluates the
> configuration — options, conditions, host facts, feature checks, dependency
> discovery, fetches — at transpile time, and lowers the resulting *concrete*
> build graph to the selected backend. Backends never receive control flow,
> variables, or unresolved names.

Everything in this document is defined by resolve mode. A future `--defer`
lowering policy for meta backends (re-expressing options/conditions as CMake
`option()`/`if()`) does not change any semantics defined here; it only changes
*where* evaluation happens. Defer mode is not part of the current model.

## 1. Lexical Structure

### 1.1 Encoding and whitespace

Source files are UTF-8. Whitespace (` `, `\t`, `\r`, `\n`) is not significant
beyond token separation. CRLF is normalized to LF.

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

String escapes: `\n`, `\t`, `\r`, `\\`, `\"`, and `\$` (a literal `$`, used to
write `\${` when a literal `${` sequence is needed in output text). Any other
escape is rejected (`L003`).

Arrays are homogeneous in kind (`S005`), may not nest (`S007`), and allow a
trailing comma. The `deps` property is the single exception: its elements may
mix identifiers (target/dependency references) and strings (raw system
libraries).

### 1.4 Interpolation

String literals support `${path}` interpolation, resolved **at transpile
time** against Melon symbols only:

```
let prefix = "/opt"
include_dirs [ "${prefix}/include" ]
message "configuring ${project.name} ${project.version}"
```

A path is a dotted name (`name`, `project.version`, `host.os`,
`parser.outputs`) with an optional numeric index (`${parser.outputs[0]}`).
Resolution rules:

- Names resolve against options, `let` variables, and the attribute namespaces
  `project`, `host`, `compiler`, declared dependencies, and declared
  `generate` blocks (§8, §9).
- Values render to text: strings verbatim, booleans as `true`/`false`,
  numbers decimal, arrays space-joined (indexing selects one element).
- An unresolved path is a hard error (`S002`). There is no pass-through to
  backend variables; backend variable references belong in `raw` blocks.

### 1.5 Identifiers

`[A-Za-z_][A-Za-z0-9_]*`. Identifiers may not consist of underscores alone
(`L004`). Keywords may not be used in identifier position (`E014`). There are
no qualified (`::`) identifiers in Melon — target names are globally unique
across the project and its subdirectories.

### 1.6 Keywords

```
project    executable  static_library  shared_library  interface
public     private     raw             if              else
option     let         message         dependency      check
generate   test        subdir          install_headers install_data
true       false       and             or              not
```

(`fetch` is a contextual key inside `dependency` bodies, not a keyword.)

### 1.7 Punctuation and operators

```
{ } [ ] ( ) , : = .
== != < > <= >= && || ! +
```

`+` concatenates two arrays or two strings (constant expression, transpile
time). Stray `&` or `|` are rejected; use `&&`/`||` or `and`/`or`.

## 2. Execution Model

Transpilation proceeds: lex → parse → sema → **configure** → graph → backend.

The configure step evaluates a *configuration context* consisting of:

| Source | Provided by |
|---|---|
| Options | `option` declarations, overridden by `-D name=value` CLI flags |
| Variables | `let` declarations (transpile-time constants) |
| Host facts | `host.os`, `host.arch` — auto-detected, overridable via `--host-os` / `--host-arch` |
| Compiler facts | `compiler.id`, `compiler.version` — detected from `--compiler` or the default toolchain |
| Feature checks | `check has_header ...` etc. — probed by compiling snippets (§6) |
| Dependency facts | `<dep>.found` — probed at transpile time (§8) |

Conditionals (`if`/`else`), interpolation, and `+` concatenation are all
evaluated against this context. Only the taken branch of a conditional is
lowered. The output build file is therefore *total*: it contains no control
flow, no variables, and no unresolved names, on every backend.

Evaluation is top-down and order-dependent: a `let` or `option` is visible
only after its declaration, and a `let` inside a taken conditional branch is
visible from that point on (flat scope within the enclosing block chain).
Redefining an option or variable is an error (`S012`).

## 3. Project

```
project "melon" {
    version   "0.5.0"
    languages [cpp]
    cpp_std   23
    pic       true
    ...
}
```

Project-level properties:

| Property | Type | Notes |
|---|---|---|
| `version` | String | Exposed as `project.version`. |
| `languages` | Identifier[] | Subset of `c`, `cpp`, `fortran`. Selects toolchains for checks and backend rules. |
| `c_std` / `cpp_std` / `fortran_std` | Number | Project-wide default standard; per-target override. |
| `pic` | Boolean | Project-wide default position-independent-code for libraries. |

A translation unit contains exactly one `project` block. Statements before or
outside it are rejected (`E016`).

## 4. Options

```
option asan : bool   = true  "Enable AddressSanitizer"
option mode : choice ["debug", "release"] = "debug"
option jobs : int    = 8
option prefix : string = "/usr/local"
```

- Types: `bool`, `int`, `string`, `choice [ <string>, ... ]`.
- The default must match the declared type (`S013`); a `choice` default must
  be one of the listed values (`S014`).
- The description string is optional and recommended.
- Overrides come from the CLI: `melon backend file.melon -Dasan=false
  -Dmode=release`. Overrides are type-checked; overriding an undeclared
  option is an error (`S015`).
- Options are the *only* user-facing configuration knobs. Everything else is
  derived.

## 5. Variables

```
let warnings = ["-Wall", "-Wextra"]
let strict   = warnings + ["-Wpedantic"]
let prefix   = "/opt/" + "local"
```

`let` declares a transpile-time constant. It is never emitted to any backend.
Values are typed (string, number, boolean, or homogeneous array) and may be
any constant expression, including `+` concatenation and attribute reads.

## 6. Expressions and Conditions

### 6.1 Operators

| Family | Melon | Precedence (highest = tightest) |
|---|---|---|
| Atom | literal, `name`, `a.b.c`, `check ...`, `(expr)`, `[ ... ]` | 6 |
| Unary | `!x`, `not x` | 5 |
| Concat | `a + b` | 4 |
| Comparison | `<`, `>`, `<=`, `>=` | 3 |
| Equality | `==`, `!=` | 2 |
| AND | `&&`, `and` | 1 |
| OR | `\|\|`, `or` | 0 |

Binary operators are left-associative. `+` requires both operands to be
arrays of the same element type, or both strings (`S016`).

### 6.2 Typing and truthiness

- `==`/`!=` compare numbers numerically, strings and booleans by value.
  Comparing different types is an error (`S017`). Version-looking strings
  (`\d+(\.\d+)*`) compare component-wise, so `compiler.version >= "15"` works.
- `<`/`>`/`<=`/`>=` apply to numbers and version strings only.
- `and`/`or`/`not` require booleans. In *condition position* (the operand of
  `if`), non-boolean values use truthiness: empty string/array is false,
  non-empty is true; `0` is false, non-zero is true. Inside composed
  expressions (`a and b`), operands must already be boolean — use explicit
  comparisons.

### 6.3 Attributes

Closed set of dotted reads:

| Attribute | Type | Meaning |
|---|---|---|
| `project.name` | String | From the `project` declaration. |
| `project.version` | String | From the `version` property. |
| `host.os` | String | `linux`, `macos`, `windows`. |
| `host.arch` | String | `x86_64`, `arm64`, ... |
| `compiler.id` | String | `gcc`, `clang`, `msvc`, `apple-clang`. |
| `compiler.version` | String | Version string of the selected compiler. |
| `<dep>.found` | Boolean | Whether dependency `<dep>` was located (§8). |
| `<gen>.outputs` | String[] | Output paths of `generate` block `<gen>` (§9). |

Anything else is `S018` (unknown attribute).

### 6.4 Feature checks

```
if check has_header "unistd.h" {
    defines private ["HAVE_UNISTD_H"]
}
if check has_flag "-fcf-protection" {
    compile_options private ["-fcf-protection"]
}
let have_mmap = check has_function "mmap"
```

Checks are boolean expressions. The transpiler compiles a probe snippet with
the project's toolchain and caches the result; a failed probe is simply
`false`, never a diagnostic. Initial check kinds: `has_header`, `has_function`,
`has_flag` (`S019` on unknown kinds). Checks require a compiler for one of the
project's `languages` to be available at transpile time; if none is found,
checks evaluate to `false` with a warning (`C001`).

### 6.5 Conditionals

```
if asan and not tsan {
    ...
} else {
    ...
}
```

The condition is evaluated at transpile time; only the taken branch is
lowered. Conditionals may appear anywhere statements or target properties
may appear.

## 7. Targets

```
executable "app" { ... }
static_library "core" { ... }
shared_library "plugin" { ... }
interface "sanitizers" { ... }
```

`interface` declares usage requirements with no compiled artifact. Target
names are globally unique across the project and all `subdir` files (`S001`).

### 7.1 Target properties

| Property | Element type | Visibility | Notes |
|---|---|---|---|
| `sources` | String[] (globs ok) | no | Files; expanded at transpile time. May include `<gen>.outputs`. |
| `include_dirs` | String[] | yes | |
| `defines` | String[] | yes | `"NAME"` or `"NAME=value"`. |
| `compile_options` | String[] | yes | |
| `link_options` | String[] | yes | Raw linker flags. |
| `deps` | mixed | yes | Identifiers name targets or dependencies; strings are raw system libraries (`"m"`, `"Catch2::Catch2"`). |
| `aliases` | String[] | no | Alternate names for libraries. |
| `c_std` / `cpp_std` / `fortran_std` | Number | no | Overrides the project default. |
| `pic` | Boolean | no | Overrides the project default. |
| `output_name` | String | no | Basename of the produced artifact. |
| `install` | Boolean | no | Emit install rules for this artifact (§11). |

Unknown properties produce `S003` with a typo suggestion. Visibility defaults
to `private` when omitted. `interface` targets reject `sources` (`S020`).

### 7.2 Globs in `sources`

Unchanged from v1: `*` (within a segment), `?` (one character), `**` (whole
segments, recursive). Expanded at transpile time against the directory that
holds the declaring `.melon` file. Zero-match patterns warn (`G006`) and are
dropped. Backends receive concrete file lists only.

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

A `dependency` declares an external dependency and binds its name as a symbol
usable in `deps` and in `<name>.found`.

- **System dependencies** are probed at transpile time with `pkg-config`
  (`--exists`, `--cflags`, `--libs`). `found` records the result. A missing
  *required* dependency is an error (`G007`) for backends that need concrete
  flags (Ninja, Make); a missing optional one evaluates `found` to `false`.
- **Fetched dependencies** are cloned at transpile time into `.melon/deps/<name>`
  (`git clone --depth 1 --branch <tag>`; `url`+`hash` for archives). Fetch
  failures are `G008`. The meta backend emits the appropriate subdirectory
  inclusion; lower backends require the fetched project to be Melon-native
  (ships its own `melon.build`), otherwise `B003`.
- `links` overrides the names placed on the consumer's link line. Default:
  `["<name>::<name>"]` for meta backends, `pkg-config --libs` output for
  lower backends.
- `version` accepts `>=`, `<=`, `==`, `>`, `<` constraints, checked against
  the discovered version at transpile time (`G009` on mismatch for required
  dependencies) and forwarded to meta backends.

The v1 constructs `package` and `fetch_content` are removed; `dependency`
covers both.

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

`generate` declares a command edge: concrete inputs, outputs (relative to the
build directory), and a command string. `${inputs}`/`${outputs}`/
`${outputs[N]}` interpolate inside `command`. The block's name is a symbol;
`<name>.outputs` evaluates to the list of output paths and may be used in
`sources`, where it also wires the dependency edge so the command runs before
the consuming target compiles.

## 10. Tests

```
test "lexer" {
    run     lexer_tests
    args    ["--verbose"]
    timeout 30
}
```

`run` names an `executable` target. Backends emit their native test
registration (CTest, a `test` phony, ...). Properties: `run` (identifier,
required), `args` (String[]), `timeout` (seconds, Number). Registering any
test enables the backend's test infrastructure.

## 11. Install

```
executable "melon" { install true }

install_headers ["include/melon"]
install_data ["docs/melon.1"] dir "share/man/man1"
```

- `install true` on a target installs the artifact to the platform's default
  location (binaries to `bin`, libraries to `lib`).
- `install_headers` installs header files or directories (preserving
  structure) to the include root.
- `install_data` installs arbitrary files; `dir` is required and interpreted
  relative to the install prefix's `share` directory unless absolute.

## 12. Subdirectories

```
subdir "tests"
```

Executes `tests/melon.build` at that point. Semantics:

- The child file is lexed, parsed, and analyzed with the *same* symbol table
  and configuration context; options and `let` variables flow downward.
- Target names remain globally unique; a child may reference targets declared
  earlier in the parent, and vice versa for later statements.
- Relative paths in the child (sources, include dirs, glob roots) re-root to
  the child's directory.
- The resulting build graph is *flat*: one graph, one output file per
  backend. No `add_subdirectory` equivalent is emitted.

v1's `include` (which included backend-language files) is removed; compose in
Melon with `subdir` or in the backend with `raw`.

## 13. Raw Blocks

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

- The backend tag is **mandatory**. A raw block is emitted only when the
  selected backend matches the tag; otherwise it is silently ignored (that is
  its documented semantics, not an error). `B003` no longer fires for raw
  blocks.
- The emitter strips the block's common leading indentation. There are no
  `@`-directives of any kind; the v1 raw preprocessor (`@WS`, `@FORMAT`,
  `@LINT`) and its `P`-code diagnostics are removed. Formatter pragmas are
  ordinary backend comments — write them literally, as above.

## 14. Messages

```
message "configuring ${project.name} ${project.version}"
```

Evaluated and printed by the transpiler at transpile time (stderr, prefixed
with source location). Never emitted to the backend.

## 15. Diagnostics

Code prefixes: `L` lexer, `E` parser, `S` sema, `C` configure (evaluation and
probing), `G` graph, `B` backend. The v1 `P` prefix (raw preprocessor) is
retired.

Changes from v1 (as implemented — see `Language.md` §13 for the full list):

- `S002` (unresolved identifier, including interpolation names) is now always
  an **Error** — there is no backend-variable escape hatch.
- `S008`/`S009`/`S010` (qualified identifiers, namespaces) are retired with
  the `namespace` construct; `G007` was folded into backend validation.
- New: `S012` option type mismatch, `S013` invalid choice default, `S014`
  invalid `+` operands, `S015` comparison type mismatch, `S016` unknown
  attribute, `S017` unknown check kind, `S018` sources on interface target,
  `S019` invalid expression type, `S021` project file structure, `C001`
  toolchain unavailable, `C002` unknown option override, `C003` option
  override type mismatch, `C004` value used before declaration, `G008` fetch
  failure, `G009` dependency version mismatch, `G010` subdir not found,
  `G011` subdir cycle, `B005` dependency unavailable.

## 16. Backend Lowering Contract

| Construct | CMake | Ninja |
|---|---|---|
| option / let / if | evaluated; nothing emitted | evaluated; nothing emitted |
| `message` | nothing (printed at transpile time) | nothing |
| targets | `add_executable` / `add_library` | compile/link rules + phony aliases |
| `pic` | `POSITION_INDEPENDENT_CODE` | `-fPIC` on the target's compiles |
| `link_options` | `target_link_options` | appended to link rule variables |
| `deps` (target) | `target_link_libraries` | dep's artifact as link input |
| `deps` (dependency) | `find_package` + `links` names; fetched → `add_subdirectory(.melon/deps/<name>)` | pkg-config flags baked in; fetched → fold if Melon-native, else `B003` |
| `deps` (string) | `target_link_libraries` verbatim | `-l<name>` heuristic (verbatim if `-`/path) |
| `generate` | `add_custom_command` | `build` edge with concrete command |
| `test` | `enable_testing()` + `add_test` | `test` phony + run rule |
| `install` | `install(TARGETS/FILES/DIRECTORY)` | `install` phony + copy rule |
| `subdir` | flattened into the single output | flattened |
| `raw <tag>` | verbatim when tag matches | verbatim when tag matches |
| standards | per-target `set_target_properties` | `-std=` in per-target flags |

## 17. Grammar

```ebnf
unit        = project ;
project     = "project" string "{" { stmt } "}" ;

stmt        = option | let | message | if | target | dependency
            | generate | test | subdir | raw
            | install_headers | install_data | project_prop ;

option      = "option" ident ":" type "=" literal [ string ] ;
type        = "bool" | "int" | "string"
            | "choice" "[" string { "," string } [ "," ] "]" ;
let         = "let" ident "=" expr ;
message     = "message" expr ;
if          = "if" expr "{" { stmt | target_prop } "}"
              [ "else" "{" { stmt | target_prop } "}" ] ;

target      = kind string "{" { target_prop | if } "}" ;
kind        = "executable" | "static_library" | "shared_library" | "interface" ;
target_prop = ident [ vis ] expr ;
project_prop = ident expr ;                       (* no visibility *)
vis         = "public" | "private" | "interface" ;

dependency  = "dependency" string [ "{" { dep_prop } "}" ] ;
dep_prop    = "version" string | "components" array
            | "links" array | "required" bool | "fetch" fetch_body ;
fetch_body  = "{" { ("git" | "url") string | "tag" string | "hash" string } "}" ;

generate    = "generate" ident "{" { gen_prop } "}" ;
gen_prop    = "inputs" array | "outputs" array | "command" expr ;

test        = "test" string "{" { test_prop } "}" ;
test_prop   = "run" ident | "args" array | "timeout" number ;

subdir      = "subdir" string ;
raw         = "raw" ident raw_block ;             (* ident = backend tag *)
install_headers = "install_headers" array ;
install_data    = "install_data" array "dir" string ;

expr        = or_expr ;
or_expr     = and_expr { ("||" | "or") and_expr } ;
and_expr    = eq_expr  { ("&&" | "and") eq_expr } ;
eq_expr     = rel_expr { ("==" | "!=") rel_expr } ;
rel_expr    = concat   { ("<" | ">" | "<=" | ">=") concat } ;
concat      = unary    { "+" unary } ;
unary       = ("!" | "not") unary | primary ;
primary     = literal | array | attribute | ident | check_expr
            | "(" expr ")" ;
attribute   = ident "." ident { "." ident } ;
check_expr  = "check" ("has_header" | "has_function" | "has_flag") expr ;
array       = "[" [ expr { "," expr } [ "," ] ] "]" ;
```

## 18. Migration from v1

| v1 | v2 |
|---|---|
| `option X = true "desc"` | `option x : bool = true "desc"` (typed) |
| `let X = v` → CMake `set()` | transpile-time constant; never emitted |
| `if COND { }` emitted as CMake `if()` | evaluated at transpile time |
| `fetch_content N { url/tag }` | `dependency "N" { fetch { git/tag } }` |
| `package "N"` | `dependency "N"` |
| `include "x.cmake"` | `subdir "dir"` (Melon) or `raw cmake { }` |
| `depends [t]` + `link ["m"]` | `deps [t, "m"]` |
| `namespace a { }` / `a::b` | removed; target names are globally unique |
| `cpp_standard 23` | `cpp_std 23` (per-target lowering) |
| `raw { @WS:0 ... }` | `raw cmake { }` (tag mandatory, auto-dedent) |
| `${CMAKE_VAR}` passthrough | error; use Melon symbols or `raw` |
| (nothing) | `check has_*`, `generate`, `test`, `install*`, `link_options`, `pic`, `output_name` |
