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

On top of the melon transpiler sits **`tibs`**, the command-line tool that
manages a project's whole lifetime and its third-party dependencies — the
Cargo-like ergonomics the project is aiming for, without CMake `FetchContent`.

```bash
cmake -S tibs -B tibs/build -G Ninja && cmake --build tibs/build

tibs new hello && cd hello
tibs add fmt --git https://github.com/fmtlib/fmt --tag 10.2.1 --link fmt::fmt
tibs run          # resolve deps → transpile build.melon → cmake → build → run
tibs vendor       # snapshot deps in-tree for offline builds
```

It is built from three pieces:

- **[`tibs/`](tibs/README.md)** — the CLI, linking everything together.
- **[`project/`](project/README.md)** — project lifecycle: `tibs.toml` manifest,
  scaffolding, the build driver (melon → CMake → cmake), `fmt`/`lint`, teardown.
- **[`package/`](package/README.md)** — the dependency manager: git/path/system
  resolution, a global cache (`~/.tibs`), `tibs.lock`, and opt-in vendoring.

Dependencies are declared in `tibs.toml`, resolved by tibs itself into a
generated CMake prelude that the build `include()`s — melon stays a pure
transpiler and never performs dependency resolution.
