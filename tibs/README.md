# tibs — the CLI

`tibs` is the umbrella command-line tool: a project + package manager for the
melon build toolchain. It ties together three libraries:

- **`tibs_project`** — lifecycle, manifest, build driver (`../project`)
- **`tibs_package`** — dependency resolution, cache, lockfile, vendoring (`../package`)
- **`melon_core`** — the melon transpiler, linked directly (`../transpiler/melon`)

## Building tibs

This directory is the top-level build for the tibs toolchain (melon still builds
standalone under `transpiler/melon/`):

```bash
cmake -S tibs -B tibs/build -G Ninja
cmake --build tibs/build
# binary: tibs/build/tibs
```

`melon_core` is compiled from the melon sources; CLI11, nlohmann_json and
toml++ are found locally or fetched on demand. Tests are opt-in:

```bash
cmake -S tibs -B tibs/build -G Ninja -DTIBS_ENABLE_TESTS=ON
cmake --build tibs/build
ctest --test-dir tibs/build --output-on-failure
```

## Quick start

```bash
tibs new hello && cd hello
tibs add fmt --git https://github.com/fmtlib/fmt --tag 10.2.1 --link fmt::fmt
# edit build.melon: add  link [ "fmt::fmt" ]  to the executable
tibs run            # resolve → transpile → cmake → build → run
tibs tree           # show the resolved dependency graph
tibs vendor         # snapshot deps into deps/ for offline builds
```

## Command reference

Run `tibs --help`. Commands group into lifecycle (`new`/`init`/`clean`/
`destroy`), build (`build`/`run`/`test`), dependencies
(`add`/`remove`/`update`/`tree`/`vendor`) and quality (`fmt`/`lint`).

See `../project/README.md` and `../package/README.md` for the design of each
half.
