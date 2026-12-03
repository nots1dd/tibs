# tibs unit tests (opt-in via -DTIBS_ENABLE_TESTS=ON).

find_package(Catch2 3 QUIET)

if(NOT Catch2_FOUND)
    message(STATUS "tibs tests: fetching Catch2 v3.8.1")
    include(FetchContent)
    FetchContent_Declare(Catch2
        GIT_REPOSITORY https://github.com/catchorg/Catch2.git
        GIT_TAG        v3.8.1
        GIT_SHALLOW    TRUE
    )
    FetchContent_MakeAvailable(Catch2)
endif()

add_executable(tibs_tests
    ManifestTests.cc
    PackageTests.cc
    CacheTests.cc
    ResolverTests.cc
    VendorTests.cc
)

target_link_libraries(tibs_tests
    PRIVATE
        tibs_project
        tibs_package
        Catch2::Catch2WithMain
)

include(CTest)
include(Catch)
catch_discover_tests(tibs_tests)
