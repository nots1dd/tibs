# ============================================================
#  tibs_project — TOML manifest model, project scaffolding,
#  the build driver (melon pipeline + cmake invocation), code
#  formatting/linting wrappers and lifecycle (clean/destroy).
#
#  Depends on tibs_package for dependency resolution + prelude
#  emission, and on melon_core for the transpiler pipeline.
# ============================================================

file(GLOB_RECURSE TIBS_PROJECT_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cc")

add_library(tibs_project STATIC ${TIBS_PROJECT_SOURCES})

target_include_directories(tibs_project
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(tibs_project
    PUBLIC
        tibs_package
        melon_core
        tomlplusplus::tomlplusplus
)

target_compile_features(tibs_project PUBLIC cxx_std_23)
