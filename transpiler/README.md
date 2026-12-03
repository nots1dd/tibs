# Melon DSL

> [!IMPORTANT]
>
> This project is still a WIP, expect lots
> of breaking changes!

Aims to be a high level language for meta build systems like CMake, Meson and other derivatives like Ninja and Make. The goal is for a declarative language that unifies the build logic among the plethora of build systems and differing syntax/logic out there.

Check out `docs/` for more detailed documentation on the language, internal structure and profiling.

## The model

Melon *is* the configure step: options, conditions, host/compiler facts,
feature checks, and dependency discovery all evaluate at transpile time, so
every backend receives a flat, concrete build graph. This is the current —
and only — language model (it was developed under the name "v2" and is now
simply *Melon*). See `melon/docs/Spec-v2.md` for the design rationale and
`melon/docs/Language.md` for the reference.

```
project "app" {
    version   "1.0.0"
    languages [cpp]
    cpp_std   23

    option asan : bool = false "Enable AddressSanitizer"

    dependency "fmt"

    executable "app" {
        sources ["src/**.cc"]
        deps    [fmt]

        if asan {
            compile_options private ["-fsanitize=address"]
            link_options    private ["-fsanitize=address"]
        }

        install true
    }

    subdir "tests"
}
```

## TODO

- Add build hooks (pre and post build)
- Defer mode for meta backends (emit CMake `option()`/`if()` instead of
  evaluating)
- `fetch` via `url` + `hash` archives (git-only today)
- Meson and Make backends
- LSP integration

Done in the current model: backend-tagged `raw` blocks (`raw cmake { ... }`), the `raw`
whitespace preprocessor is gone (blocks auto-dedent), namespaces were
dropped in favor of globally-unique target names, `link`/`depends` merged
into `deps`, `option` gained types.
