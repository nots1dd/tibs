# tibs:package

`tibs_package` is the **dependency manager** half of tibs. It resolves a
project's third-party dependencies *itself* — a global cache, a lockfile and
opt-in vendoring, in the spirit of Cargo and git submodules — instead of
delegating to CMake `FetchContent`.

## Model

Dependencies are declared in `tibs.toml` under `[dependencies]` and resolved
into a generated CMake **prelude** that the build `include()`s. Melon never sees
dependency resolution — it only emits the project's own targets — keeping the
transpiler true to "melon is not a package manager".

```
tibs.toml [dependencies]
        │
        ▼
   Resolver ──► global cache  (~/.tibs/cache/git/<repo>/<commit>)
        │       or deps/<name> (vendored)  or find_package (system/conan/vcpkg)
        ▼
   tibs.lock  (exact pins)
        │
        ▼
   _tibs/dependencies.cmake  ──include()──►  generated CMakeLists.txt
```

## Dependency sources

| Source  | `tibs.toml` syntax | How it's wired into CMake |
|---------|--------------------|---------------------------|
| **git**    | `{ git = "URL", tag = "v1", link = "fmt::fmt" }` (or `branch` / `rev`) | fetched to the cache at the exact commit → `add_subdirectory` (or an `INTERFACE` target if header-only) |
| **path**   | `{ path = "../mylib" }` | canonicalised → `add_subdirectory` of the local tree |
| **system** | `{ system = true }` | `find_package(<name> REQUIRED)` |
| **conan**  | `{ conan = "boost/1.84.0" }` | `find_package(<name> REQUIRED)` *(bridge — see below)* |
| **vcpkg**  | `{ vcpkg = "zlib" }` | `find_package(<name> REQUIRED)` *(bridge — see below)* |

`link` overrides the CMake target name the project links against (defaults to
the dependency name). Reference it from `build.melon` via `link [ "fmt::fmt" ]`.

### Header resolution

Adding a source dependency is enough to `#include` its headers — you don't have
to wire up an explicit link first. For every source dep the prelude detects the
public header roots (`include/`, `single_include/`, `inc/`, else the repo root)
and puts them on the project's include path via `include_directories(SYSTEM …)`.
So after `tibs add ankerl --git …/unordered_dense.git`, `#include
"ankerl/unordered_dense.h"` just works. (A dep that also needs *linking* — a
compiled library — still requires `link [ "<target>" ]`; headers alone never do.)
They are added as SYSTEM includes so third-party headers don't trip the
project's own warning flags.

## Resolution

`Resolver` performs a depth-first walk of the dependency graph:

- **git** deps are pinned to an exact commit (`git ls-remote`) and fetched once
  into the content-addressed cache, shared across all projects on the machine.
- **path** deps are canonicalised and validated.
- **transitive** deps are discovered by reading each source dep's own
  `tibs.toml`.
- **cycles** and **conflicting pins** for the same dependency name are detected
  and reported as errors.
- output is emitted in dependency order (dependencies before dependents) so the
  prelude's `add_subdirectory` calls are always valid.

## Cache & vendoring (hybrid)

- **Default**: deps live in `$TIBS_HOME` (default `~/.tibs`), keyed by commit,
  and are pinned in `tibs.lock` (committed to VCS for reproducibility).
- **`tibs vendor`**: copies source deps into `deps/<name>` (stripping `.git`).
  The resolver then prefers the vendored copy and skips fetching entirely, so
  the project builds fully offline / air-gapped. Vendored deps are emitted in
  the prelude as paths *relative to the project root*, so the generated
  `CMakeLists.txt` + `_tibs/dependencies.cmake` can be committed and built by
  consumers with nothing but CMake (see the root README). Re-running `vendor`
  is idempotent — an already-vendored dep is kept as-is.

## Cache manager

The global cache is a real, inspectable store, managed via `tibs cache`:

| Command | Action |
|---------|--------|
| `tibs cache list` (`ls`) | list every cached package with its **version, commit, size, on-disk location, and usage** (which projects reference it) |
| `tibs cache remove <pkg>` | delete one package (by name, slug, or commit prefix) and reclaim its space |
| `tibs cache clean [--yes]` | delete the entire cache |
| `tibs cache update [<pkg>]` | re-fetch a package's tag/branch to the latest commit (no-op for commit pins) |

Git fetches show an animated progress spinner with an elapsed timer on a TTY,
falling back to a single static line + dimmed git output when stderr is piped.
`tibs tree` reads `tibs.lock` directly (an instant local read) and only resolves
over the network when no lock exists yet.

`CacheManager` keeps a metadata index at `$TIBS_HOME/cache/index.toml` recording
each checkout's `url`/`ref`/`commit`, last-used time and the **set of consuming
project roots** — provenance and usage the content-addressed directory layout
alone can't express. `tibs cache list` reconciles the index against what is
actually on disk, so checkouts the index never saw (e.g. pre-index caches) still
appear as orphan entries, and stale index rows are flagged "missing on disk".
Sizes are computed live.

The resolver records every cache fetch into this index (name + consuming
project), which is what powers the usage column and the rule below.

## Preferring `.tibs` over system

If a dependency is declared `system` (i.e. `find_package`) **but the same
package is already present in the `.tibs` cache as a buildable CMake project**,
tibs prefers the cached copy: the resolver matches by name via
`CacheManager::find_by_name`, and the prelude emits `add_subdirectory(<cache>)`
instead of `find_package(<name> REQUIRED)`. This makes a tibs-managed,
version-pinned copy win over whatever happens to be installed system-wide; when
no cached copy exists, it transparently falls back to `find_package`.

## Conan / vcpkg bridge

The conan and vcpkg source kinds are parsed, locked and surfaced through
`find_package`, assuming the package is discoverable on `CMAKE_PREFIX_PATH`.
Driving `conan install` / `vcpkg install` automatically (and wiring the
generated toolchain) is the next increment of the bridge.

## Layout

```
package/
├── include/Tibs/
│   ├── Console.hpp            shared status/diagnostic output (used tool-wide)
│   ├── Error.hpp              TibsError
│   ├── Process.hpp            fork/exec process runner (git, cmake, …)
│   └── Package/
│       ├── DependencySource.hpp   DependencySpec + SourceKind
│       ├── ManifestDeps.hpp       parse [dependencies] (shared with project)
│       ├── ResolvedDependency.hpp resolved node model
│       ├── Cache.hpp              $TIBS_HOME cache paths + index location
│       ├── CacheManager.hpp       cache inventory: list/size/usage/remove/clean
│       ├── GitSource.hpp          fetch + pin git deps
│       ├── Resolver.hpp           transitive resolution, cycles, conflicts
│       ├── Lockfile.hpp           tibs.lock (de)serialisation
│       ├── Vendor.hpp             in-tree vendoring
│       ├── DependencyPrelude.hpp  emit _tibs/dependencies.cmake
│       └── TomlString.hpp         TOML string escaping for tibs-written files
└── src/                       (implementations)
```
