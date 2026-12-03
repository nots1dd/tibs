# tibs:project

`tibs_project` is the **project manager** half of tibs. It owns a project's
whole lifetime — creation → build/run/test → teardown — and the code-quality
wrappers, sitting on top of `tibs_package` (dependencies) and `melon_core` (the
transpiler).

## The manifest: `tibs.toml`

A project is defined by a `tibs.toml` at its root:

```toml
[project]
name = "myapp"
version = "0.1.0"
language = "cpp"        # cpp | c | fortran
cpp_standard = 20
build = "build.melon"   # the melon build-graph file describing the targets

[dependencies]
fmt = { git = "https://github.com/fmtlib/fmt", tag = "10.2.1", link = "fmt::fmt" }
```

`tibs.toml` carries metadata + dependencies; `build.melon` (owned and edited by
you) describes the actual build targets in the melon DSL. External dependencies
are linked from `build.melon` via `deps [ "fmt::fmt" ]`.

`cpp_standard` in the manifest is the default C++ standard, applied to every
target that does not declare `cpp_std` itself in `build.melon` (an explicit
`cpp_std` wins). Changing it in `tibs.toml` and rebuilding is enough — the
generated `CMakeLists.txt` picks it up.

## Lifecycle commands

| Command | Action |
|---------|--------|
| `tibs new <name>` | scaffold a new project dir (manifest, `build.melon`, `src/main.cpp`, `.gitignore`, `git init`) |
| `tibs init` | scaffold in the current directory (existing files such as `src/main.cpp` and `.gitignore` are kept, never overwritten) |
| `tibs build [--release]` | resolve deps → transpile `build.melon` → configure → compile |
| `tibs run [--release] [args…]` | build, then run the project's executable |
| `tibs test [--release]` | build, then run `ctest` |
| `tibs clean` | remove the build directory |
| `tibs destroy [--yes]` | remove all tibs-generated artifacts (build/, generated `CMakeLists.txt`, `tibs.lock`, `_tibs/`, `deps/`) |
| `tibs fmt` | run `clang-format -i` over `src/` + `include/` |
| `tibs lint` | run `clang-tidy` (using `build/compile_commands.json`) |
| `tibs doctor` | check the host toolchain + tibs environment (see below) |
| `tibs melon …` | run the melon transpiler directly; forwards verbatim (so `tibs melon -h` is identical to `melon -h`) |

## `tibs doctor`

`Doctor` (`Tibs/Project/Doctor.hpp`) probes the tools tibs leans on and prints a
grouped health report, marking each **required** / **recommended** / **optional**:

- **Compiler toolchain** — a C and a C++ compiler (`cc`/`gcc`/`clang`, `c++`/`g++`/`clang++`) *(required)*
- **Build systems** — `cmake`, `ninja` *(required — tibs builds with `-G Ninja`)*; `make`, `meson` *(optional)*
- **Linkers** — `ld` *(required)* and a fast linker `mold`/`ld.lld`/`ld.gold` *(recommended)*
- **Compile cache** — `ccache` *(recommended)*
- **Code quality** — `clang-format`, `clang-tidy` *(recommended; back `tibs fmt`/`lint`)*
- **Version control** — `git` *(required for git deps + scaffolding)*
- **tibs** — the linked melon version and the package cache location/size

Each tool's `--version` is shown when present. The command exits non-zero if any
**required** tool is missing, so it doubles as a CI preflight gate.

(Dependency commands — `add`/`remove`/`update`/`tree`/`vendor` — live in the
package layer; see `package/README.md`.)

## Build flow

```
tibs build
  ├─ Manifest::load(tibs.toml)
  ├─ Resolver::resolve  → tibs.lock + _tibs/dependencies.cmake   (package layer)
  ├─ MelonDriver::transpile_cmake(build.melon)  → CMake text     (melon_core)
  ├─ inject  include("_tibs/dependencies.cmake")  after project()
  ├─ write CMakeLists.txt
  ├─ cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=…
  └─ cmake --build build
```

The melon transpiler emits *only* the project's own targets; tibs prepends the
dependency-prelude `include()` when writing the file, so no melon changes are
needed and CMake `FetchContent` is never used for managed deps.

## Layout

```
project/
├── include/Tibs/Project/
│   ├── Manifest.hpp      tibs.toml model (load / to_toml / save / scaffold)
│   ├── Workspace.hpp     locate project root + canonical paths
│   ├── Scaffold.hpp      `new` / `init`
│   ├── MelonDriver.hpp   run the melon pipeline → CMake text
│   ├── BuildDriver.hpp   resolve → transpile → cmake build / run / test
│   ├── Lifecycle.hpp     clean / destroy
│   └── Format.hpp        clang-format / clang-tidy wrappers
└── src/                  (implementations)
```
