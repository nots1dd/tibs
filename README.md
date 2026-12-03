> [!IMPORTANT]
> 
> This project is still a WIP!
> 

# tibs

tibs (`Transpiler Infrastructure for Build Systems`) aims to be an upcoming compiler infrastructure for existing C/C++ build systems like `CMake`, `Make`,
`Autoconf`, `Ninja`, so on.

## Why?

I find CMake syntax to be ugly and hard to write (not a fan of lisp style syntax) and the sheer verbosity I find myself
writing in multiple CMake files just to get a decent build system and project management going in CMake made me consider
making this project.

Aside from this, the complexity of managing a C/C++ project to ensure it works for cross platform, with testing, introducing 3rd party deps,
running system checks for headers, and much more is not what modern day programming needs to be about. Tibs (eventually) should allow you to use one language and build system logic for ALL your projects, and with the strong declarative modern syntax it has, you can focus more on the actual project itself rather than writing a super long almost glorified build infrastructure that will not carry over.

Some purists maybe ready to defend their build system of choice but the point is not to shame on them, because I don't think anything now or in the future can even begin to replace the older build systems that power most new or archaic C/C++ or even fortran projects. The goal of tibs is not to replace your beloved build system but rather empower you with a high lever interface of working with it without wasting your time or tokens on it.

### Why not a new build system itself?

Because it requires effort for the user to shift their build system entirely. Most projects are either too inertial to move or due to the new language barrier and hassle will simply choose not to. While C++ has some good projects like `conan` that have decentralized packages we can install from, there is as such no popular **project manager** or **unified build system** we can rely on, and likely there never will be. The only solution is to integrate them all into a higher DSL - with the goal of writing a high level language that can emit to any backend build system that your project runs on. 

## Spec

I am still coming up with the DSL spec for the transpiler, current progress and my plan can be found [here](https://github.com/nots1dd/d4cm/blob/dev/transpiler/README.md)

## The `tibs` tool — project & package manager

On top of the melon transpiler sits **`tibs`**, the CLI tool that
manages a project's whole lifetime and its third-party dependencies — the
Cargo-like ergonomics the project is aiming for, without CMake `FetchContent` or anything alike.

What it does, end to end (with CMake backend as an example):

```
tibs build
  ├─ read tibs.toml                       (project layer)
  ├─ resolve deps → tibs.lock             (package layer)
  │   + _tibs/dependencies.cmake          (the CMake "dependency prelude")
  ├─ transpile build.melon → CMakeLists.txt   (melon, pure transpiler)
  ├─ cmake -S . -B build -G Ninja
  └─ cmake --build build
```

Melon never performs dependency resolution, and the generated build uses only
standard `add_subdirectory` / `find_package` — no FetchContent, no tibs runtime.

### Quick start

```bash
cmake -S tibs -B tibs/build -G Ninja && cmake --build tibs/build

tibs new hello && cd hello
tibs add fmt --git https://github.com/fmtlib/fmt --tag 10.2.1 --link fmt::fmt
# edit build.melon: add  deps [ "fmt::fmt" ]  to the executable
tibs run            # resolve → transpile → cmake → build → run
tibs tree           # show the pinned dependency graph
tibs vendor         # snapshot deps into deps/ for offline builds
```

### Commands

| Command | Action |
|---------|--------|
| `tibs new <name>` | scaffold a project: `tibs.toml`, `build.melon`, `src/main.cpp`, `.gitignore`, `git init` |
| `tibs init` | scaffold in the current directory (never overwrites existing files) |
| `tibs build [--release]` | resolve deps → transpile `build.melon` → configure → compile |
| `tibs run [--release] [args…]` | build, then run the project's executable |
| `tibs test [--release]` | build, then run `ctest` |
| `tibs clean` | remove the build directory |
| `tibs destroy [--yes]` | remove all tibs-generated artifacts (`build/`, generated `CMakeLists.txt`, `tibs.lock`, `_tibs/`, `deps/`) |
| `tibs add <name> <source>` | add a dependency to `tibs.toml` and refresh `tibs.lock` (sources below; conan/vcpkg packages are auto-installed when missing from their cache) |
| `tibs remove <name>` | remove a dependency from `tibs.toml` |
| `tibs update` | re-resolve all deps from the network and refresh `tibs.lock` |
| `tibs tree` | print the pinned dependency graph (instant local read of `tibs.lock`) |
| `tibs vendor` | copy source deps into `deps/` — build fully offline afterwards |
| `tibs cache list` (`ls`) | list cached packages: version, commit, size, location, usage — plus per-section statistics for the conan cache and vcpkg installed trees when those tools are installed |
| `tibs cache remove <pkg> [--global]` | delete a cached package (name, slug or commit prefix) — searches the tibs cache **and** the conan/vcpkg caches; when found in more than one, it asks which to delete from, unless `--global` removes from all |
| `tibs cache clean [--yes]` | delete the whole global cache |
| `tibs cache update [<pkg>]` | re-fetch a package's tag/branch to its latest commit |
| `tibs fmt` / `tibs lint` | `clang-format` / `clang-tidy` over the sources |
| `tibs doctor` | probe the toolchain (compilers, cmake, ninja, git, …); exits non-zero if a *required* tool is missing — usable as a CI preflight gate |
| `tibs melon …` | run the melon transpiler directly; forwards verbatim (`tibs melon -h` ≡ `melon -h`) |

Global flags: `--no-color`, `--ascii`, `--no-banner`, `--version` (`-V`).

### The manifest: `tibs.toml`

```toml
[project]
name = "myapp"
version = "0.1.0"
language = "cpp"          # cpp | c | fortran
cpp_standard = 20
build = "build.melon"     # the melon build-graph file

[dependencies]
fmt     = { git = "https://github.com/fmtlib/fmt", tag = "10.2.1", link = "fmt::fmt" }
mylib   = { path = "../mylib" }
boost   = { conan = "boost/1.84.0" }
zlib    = { vcpkg = "zlib" }
OpenSSL = { system = true }
```

`tibs.toml` carries metadata + dependencies; `build.melon` (owned and edited by
you) describes the actual build targets in the melon DSL — see
[`transpiler/README.md`](transpiler/README.md) and `transpiler/melon/docs/` for
the language spec. External deps are linked from `build.melon` via
`deps [ "fmt::fmt" ]`.

The manifest's `cpp_standard` is the default C++ standard: it applies to every
target that doesn't declare `cpp_std` itself in `build.melon`. An explicit
`cpp_std` in `build.melon` supersedes the one mentioned in `tibs.toml`. Ensure that
they either match or do not mention it in the melon file for consistency.

### Dependency sources

| Source | `tibs.toml` syntax | Wired into CMake as |
|--------|--------------------|---------------------|
| **git** | `{ git = "URL", tag = "v1", link = "fmt::fmt" }` (or `branch` / `rev`; `tag` and `branch` are mutually exclusive) | pinned to an exact commit, fetched once into the shared cache → `add_subdirectory` (or a synthesised `INTERFACE` target if header-only) |
| **path** | `{ path = "../mylib" }` | canonicalised → `add_subdirectory` of the local tree |
| **system** | `{ system = true }` | `find_package(<name> REQUIRED)` |
| **conan** | `{ conan = "boost/1.84.0" }` | detected in the local conan cache → INTERFACE target; otherwise `find_package(<name> REQUIRED)` (bridge) |
| **vcpkg** | `{ vcpkg = "zlib" }` | detected in the vcpkg installed tree → INTERFACE target; otherwise `find_package(<name> REQUIRED)` (bridge) |

`link` overrides the CMake target name (defaults to the dep name). Header-only
usage needs nothing more: the prelude detects public header roots
(`include/`, `single_include/`, `inc/`, else the repo root) and puts them on
your include path as SYSTEM headers, so `#include "ankerl/unordered_dense.h"`
works right after `tibs add`.

### Adding dependencies (`tibs add`)

Each source kind maps to one set of `tibs add` flags:

```bash
# git — pinned by tag (--tag also accepts a branch; --rev pins an exact commit)
tibs add fmt --git https://github.com/fmtlib/fmt --tag 10.2.1 --link fmt::fmt

# path — a local directory (monorepo layout or development override)
tibs add mylib --path ../mylib

# system — found via find_package (e.g. an installed OpenSSL)
tibs add OpenSSL --system

# conan — a conan package reference, surfaced via find_package
tibs add boost --conan boost/1.84.0

# vcpkg — a vcpkg port name, surfaced via find_package
tibs add zlib --vcpkg zlib
```

Exactly one source flag (`--git` / `--path` / `--system` / `--conan` /
`--vcpkg`) must be given per invocation. If `--tag` and `--rev` are both
given, the exact commit in `--rev` wins. `--link` is optional and overrides
the CMake target the project links against (defaults to the dependency
name). Adding a name that already exists replaces its entry in `tibs.toml`.

For conan and vcpkg deps, tibs first probes the native local cache (the conan
cache via `conan list` / `conan cache path`, the vcpkg installed tree via
`$VCPKG_ROOT` or the `vcpkg` executable). When the package is already there it
is wired directly into the build as an interface target — no install step and
no toolchain wiring needed. When the tool is installed but the package is
missing from its cache, `tibs add` runs `conan install` / `vcpkg install`
automatically.

Adding a conan/vcpkg dep is all-or-nothing: if the tool isn't installed, or
the install fails, `tibs add` fails with an error and leaves `tibs.toml`
untouched. The `find_package` fallback only applies to conan/vcpkg deps that
were written into `tibs.toml` by hand and whose native cache doesn't have the
package — those assume the package is discoverable at build time (e.g. on
`CMAKE_PREFIX_PATH` or under the vcpkg toolchain).

`tibs add` also refreshes `tibs.lock` right away, so the new dep is pinned
immediately (unchanged deps keep their locked pins and skip the network).

Resolution details to note:

- A git dep is pinned to an exact commit and
  fetched once into a shared, machine-wide cache (`~/.tibs`). From then on,
  *every* project that pins the same commit reuses the same checkout — no
  re-downloads, no per-project copies, no version drift between projects.
- `tibs.lock` records the exact pins so teammates and CI
  reproduce the same builds. Commit it. As long as your manifest doesn't
  change, tibs reuses the locked commits and never touches the network.
- If a dep has its own `tibs.toml`, its deps are
  pulled in automatically. Two deps asking for conflicting versions of the same
  package — or a dependency cycle — is reported as an error, not silently
  resolved.
- `tibs vendor` copies source deps into
  `deps/<name>`; from then on the project builds with zero network access. It's
  safe to re-run — already-vendored deps are kept as-is.
- If you declare a dep as `system` but the
  same package is already in the tibs cache, the cached copy wins — your build
  uses the version you pinned, not whatever happens to be installed.

### Beyond CMake: other backends

Dependency resolution is independent of the backend. The cache, the lockfile
and vendoring are managed entirely by tibs; none of it is tied to the generated
build files. Melon currently emits CMake and Ninja, and more backends are
planned (Meson, GN, Make, …). What that means in practice:

- `tibs.toml` and `tibs.lock` are backend-independent. The resolved dependency
  graph is computed once and handed to whichever backend is selected; only the
  emitted build files change. Today's build includes a generated
  `dependencies.cmake` prelude; a new backend would receive the equivalent
  wiring in its own syntax instead.
- The cache is shared between backends. A dep fetched for a CMake project is
  already on disk for a Meson or Makefile project that pins the same commit.
- tibs does not use each backend's own dependency mechanism (FetchContent,
  Meson wraps, GN fetch rules, Make download recipes). Dependencies are
  resolved by tibs and passed to the backend as source trees on disk.

The layout docs are in [`tibs/`](tibs/README.md) (CLI),
[`project/`](project/README.md) (manifest, scaffolding, build driver) and
[`package/`](package/README.md) (resolver, cache, lockfile, vendoring).
[`transpiler`](transpiler/README.md) (the melon transpiler and language)

### Adopting tibs in an existing project

```bash
cd my-project
tibs init          # writes tibs.toml + build.melon; existing files are kept as-is
tibs doctor        # sanity-check the toolchain
```

`tibs init` never overwrites: an existing `src/main.cpp` or `.gitignore` is
left untouched. From there you own `build.melon` — point its `sources` at your
real source files, add libraries/executables, and declare any third-party deps
with `tibs add`. Your previous build system can stay in place while you
migrate; tibs only writes `build/` and the files it generates.

### Consuming a tibs-managed project *without* tibs

A tibs project builds into **plain CMake and Ninja** — there is no tibs runtime,
plugin or FetchContent call in the generated files. Consumers who don't want to
install tibs are served by committing the generated output:

```bash
# on the maintainer's machine:
tibs vendor        # snapshot deps into deps/ (relative paths in the prelude)
tibs build         # generates CMakeLists.txt + _tibs/dependencies.cmake
git add deps tibs.lock CMakeLists.txt _tibs
```

Because the prelude emits vendored deps as *relative* `add_subdirectory` paths,
a consumer can then build with nothing but CMake:

```bash
cmake -S . -B build -G Ninja && cmake --build build
```

Two caveats:

- deps declared `system` — plus `conan`/`vcpkg` deps that were *not* found in
  the native cache — emit plain `find_package`, so those consumers just need
  the package installed (or on `CMAKE_PREFIX_PATH`): the normal CMake
  workflow, no tibs involved.
- cache-backed paths are machine-specific: non-vendored git deps use the
  tibs cache, and conan/vcpkg deps detected in a native cache use that tool's
  cache folder — both are written into the prelude with absolute paths. So
  committing the generated files only travels portably after `tibs vendor`
  (or with `system`-style deps). `tibs.lock` alone is always safe to commit —
  it pins versions but requires tibs to re-resolve.
