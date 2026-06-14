# ============================================================
#  tibs — Transpiler Infrastructure for Build Systems
#  Umbrella build: the project + package manager that drives
#  the melon transpiler (melon_core) and shells out to cmake.
#
#  This is the top-level build for the tibs toolchain. Melon
#  itself still builds standalone under transpiler/melon; here
#  we consume melon_core directly as a library.
# ============================================================

cmake_minimum_required(VERSION 3.20)
project(tibs LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# Where the melon transpiler sources live (sibling subtree).
set(TIBS_MELON_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../transpiler/melon"
    CACHE PATH "Path to the melon transpiler source tree")

# ------------------------------------------------------------
# Third-party (header-only) dependencies.
#
# melon_core transitively needs CLI11 (its CLIApplication.cc)
# and nlohmann_json (its ASTJsonDumper.cc). tibs itself needs
# CLI11 + toml++. Prefer an installed copy, fall back to a
# pinned FetchContent so a fresh checkout still configures.
# ------------------------------------------------------------
include(FetchContent)

function(tibs_require_header_lib pkg target gh_url gh_tag)
    find_package(${pkg} QUIET)
    if(NOT ${pkg}_FOUND AND NOT TARGET ${target})
        message(STATUS "tibs: fetching ${pkg} (${gh_tag})")
        FetchContent_Declare(${pkg}
            GIT_REPOSITORY ${gh_url}
            GIT_TAG        ${gh_tag}
            GIT_SHALLOW    TRUE
        )
        FetchContent_MakeAvailable(${pkg})
    endif()
endfunction()

tibs_require_header_lib(CLI11          CLI11::CLI11                   https://github.com/CLIUtils/CLI11.git    v2.4.2)
tibs_require_header_lib(nlohmann_json  nlohmann_json::nlohmann_json   https://github.com/nlohmann/json.git     v3.11.3)
tibs_require_header_lib(tomlplusplus   tomlplusplus::tomlplusplus     https://github.com/marzer/tomlplusplus.git v3.4.0)

# ------------------------------------------------------------
# melon_core — built straight from the transpiler sources.
# Globbed so it tracks melon's source list without duplicating
# the bootstrap manifest here (main.cpp is *.cpp, so the *.cc
# glob naturally excludes the melon CLI entry point).
# ------------------------------------------------------------
file(GLOB_RECURSE TIBS_MELON_CORE_SOURCES CONFIGURE_DEPENDS
    "${TIBS_MELON_DIR}/src/*.cc")

add_library(melon_core STATIC ${TIBS_MELON_CORE_SOURCES})
target_include_directories(melon_core PUBLIC "${TIBS_MELON_DIR}/include")
target_link_libraries(melon_core
    PUBLIC
        CLI11::CLI11
        nlohmann_json::nlohmann_json
)
target_compile_features(melon_core PUBLIC cxx_std_23)

# ------------------------------------------------------------
# tibs component libraries (siblings of this directory).
# ------------------------------------------------------------
add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../package" "${CMAKE_BINARY_DIR}/tibs_package")
add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../project" "${CMAKE_BINARY_DIR}/tibs_project")

# ------------------------------------------------------------
# tibs executable.
# ------------------------------------------------------------
file(GLOB_RECURSE TIBS_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cc"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp")

add_executable(tibs ${TIBS_SOURCES})
target_include_directories(tibs PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(tibs
    PRIVATE
        tibs_project
        tibs_package
        melon_core
        CLI11::CLI11
)

# ------------------------------------------------------------
# Tests (opt-in; Catch2 fetched on demand).
# ------------------------------------------------------------
option(TIBS_ENABLE_TESTS "Build tibs unit tests" OFF)
if(TIBS_ENABLE_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

message(STATUS "tibs: configured (melon sources: ${TIBS_MELON_DIR})")
