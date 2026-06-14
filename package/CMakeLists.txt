# ============================================================
#  tibs_package — dependency model, resolver, lockfile, cache,
#  vendoring and the CMake dependency-prelude emitter.
#
#  Consumed by the top-level tibs/ build (which defines the
#  melon_core and toml++ targets this library links against).
# ============================================================

file(GLOB_RECURSE TIBS_PACKAGE_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cc")

add_library(tibs_package STATIC ${TIBS_PACKAGE_SOURCES})

target_include_directories(tibs_package
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(tibs_package
    PUBLIC
        melon_core
        tomlplusplus::tomlplusplus
)

target_compile_features(tibs_package PUBLIC cxx_std_23)
