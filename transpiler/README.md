# Melon DSL

> [!IMPORTANT]
> 
> This project is still a WIP, expect lots 
> of breaking changes!
> 

Aims to be a high level language for meta build systems like CMake, Meson and other derivatives like Ninja and Make. The goal is for a declarative language that unifies the build logic among the plethora of build systems and differing syntax/logic out there.

Check out `docs/` for more detailed documentation on the language, internal structure and profiling.

## TODO

- Add build hooks (pre and post build)
- Make `raw` block more backend specific (ex: `raw cmake {}`)
- Figure out namespacing
- Write doc on usage and spec (particularly regarding `link`/`depends` blocks, regex, cmake specific syntax, etc.)
- Dropping some tokens if possible (like `option` feels too out of place)
- Make whitespace pre-processing directive cascading with respect to the directive (ex: if WS set to 0, any subsequent whitespace needs to be 0 + x where x is the additional whitespace)

Final render (expected):

```melon 
raw
{
    @WS:0
    if (OK)
        <> # this whitespace is also taken as 0 but it should be 0 + 2
        <>
    endif()
}
```

Should emit to:

```cmake
if (OK)
    <>
    <>
endif()
```
