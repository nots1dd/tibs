#include <catch2/catch_test_macros.hpp>

#include <sstream>

#include <Melon/Backend/BackendContext.hpp>
#include <Melon/Backend/BackendLoweringPass.hpp>
#include <Melon/Backend/Backends/CMakeBackend.hpp>
#include <Melon/CLI/FrontendPipeline.hpp>

namespace
{

auto render(const std::string& source) -> std::string
{
  auto result = Melon::FrontendPipeline::graph_source("props.melon", source);

  REQUIRE(result.success);
  REQUIRE(result.semantic_diagnostics.empty());

  Melon::BackendContext      backend_context;
  Melon::BackendLoweringPass lowering{backend_context};

  auto backend_graph = lowering.run(result.build_graph);

  std::stringstream  stream;
  Melon::CMakeBackend backend;

  backend.emit(stream, backend_graph);

  return stream.str();
}

} // namespace

TEST_CASE("compile_options emits target_compile_options with visibility")
{
  const std::string source = R"(
    project "app" {
      static_library "core" {
        compile_options public  [ "-Wall" ]
        compile_options private [ "-O3" ]
      }
    }
  )";

  const auto output = render(source);

  REQUIRE(output.find("target_compile_options(core") != std::string::npos);
  REQUIRE(output.find("PUBLIC\n        -Wall") != std::string::npos);
  REQUIRE(output.find("PRIVATE\n        -O3") != std::string::npos);
}

TEST_CASE("link emits target_link_libraries with raw names and visibility")
{
  const std::string source = R"(
    project "app" {
      executable "app" {
        link public  [ "fmt::fmt" ]
        link private [ "pthread", "m" ]
      }
    }
  )";

  const auto output = render(source);

  REQUIRE(output.find("target_link_libraries(app") != std::string::npos);
  REQUIRE(output.find("PUBLIC\n        fmt::fmt") != std::string::npos);
  REQUIRE(output.find("PRIVATE\n        pthread\n        m") != std::string::npos);
}

TEST_CASE("link and depends emit independent target_link_libraries calls")
{
  const std::string source = R"(
    project "app" {
      static_library "core" {}

      executable "app" {
        depends [ core ]
        link    [ "pthread" ]
      }
    }
  )";

  const auto output = render(source);

  //
  // both go through target_link_libraries, but they are separate calls so the
  // generated file mirrors the source distinction.
  //

  REQUIRE(output.find("PRIVATE\n        core") != std::string::npos);
  REQUIRE(output.find("PRIVATE\n        pthread") != std::string::npos);
}

TEST_CASE("project-scope cpp_standard lowers to set(CMAKE_CXX_STANDARD ...)")
{
  const std::string source = R"(
    project "app" {
      cpp_standard 23
      c_standard 11
      fortran_standard 2008
    }
  )";

  const auto output = render(source);

  REQUIRE(output.find("set(CMAKE_CXX_STANDARD 23)") != std::string::npos);
  REQUIRE(output.find("set(CMAKE_C_STANDARD 11)") != std::string::npos);
  REQUIRE(output.find("set(CMAKE_Fortran_STANDARD 2008)") != std::string::npos);
}

TEST_CASE("target-scope cpp_standard lowers to set_target_properties")
{
  const std::string source = R"(
    project "app" {
      static_library "core" {
        cpp_standard 20
      }
    }
  )";

  const auto output = render(source);

  REQUIRE(output.find("set_target_properties(core PROPERTIES") != std::string::npos);
  REQUIRE(output.find("CXX_STANDARD 20") != std::string::npos);
}

TEST_CASE("aliases emit add_library(... ALIAS ...) per name")
{
  const std::string source = R"(
    project "app" {
      static_library "core" {
        aliases [ "Demo::core", "demo_core" ]
      }
    }
  )";

  const auto output = render(source);

  REQUIRE(output.find("add_library(Demo::core ALIAS core)") != std::string::npos);
  REQUIRE(output.find("add_library(demo_core ALIAS core)") != std::string::npos);
}

TEST_CASE("aliases are suppressed on executable targets")
{
  const std::string source = R"(
    project "app" {
      executable "app" {
        aliases [ "Demo::app" ]
      }
    }
  )";

  const auto output = render(source);

  //
  // CMake forbids ALIAS on executables; the backend silently drops them so
  // the emitted file remains valid CMake. (A future B-class diagnostic could
  // upgrade this to a hard error.)
  //

  REQUIRE(output.find("ALIAS") == std::string::npos);
}

TEST_CASE("defines split by visibility produce one target_compile_definitions per group")
{
  //
  // regression: BackendLoweringPass dropped Define::visibility and emit_defines
  // hardcoded PRIVATE, so `defines public [...]` silently lost its keyword.
  // Also: GraphLoweringPass used to call defines.clear() on each declaration,
  // discarding the prior entry — now they accumulate, matching CMake's
  // target_compile_definitions semantics.
  //

  const std::string source = R"(
    project "app" {
      static_library "core" {
        defines public  [ "EXPORTED_API" ]
        defines private [ "INTERNAL_FLAG=1" ]
      }
    }
  )";

  const auto output = render(source);

  REQUIRE(output.find("PUBLIC\n        EXPORTED_API") != std::string::npos);
  REQUIRE(output.find("PRIVATE\n        INTERNAL_FLAG=1") != std::string::npos);
}

TEST_CASE("split sources across multiple declarations accumulate, not overwrite")
{
  const std::string source = R"(
    project "app" {
      static_library "core" {
        sources [ "src/a.cpp" ]
        sources [ "src/b.cpp", "src/c.cpp" ]
      }
    }
  )";

  auto result = Melon::FrontendPipeline::graph_source("acc.melon", source);

  //
  // FilesystemValidationPass will likely emit G003 because these paths do not
  // exist, but the BuildGraph itself was populated before validation ran —
  // and that population is what we are checking here. Skip the success flag.
  //

  REQUIRE(result.build_graph.targets.size() == 1);

  const auto& sources = result.build_graph.targets.front()->sources;

  REQUIRE(sources.size() == 3);
}

TEST_CASE("package emits find_package(name REQUIRED)")
{
  const std::string source = R"(
    project "app" {
      package "fmt"
      package "Boost"
    }
  )";

  const auto output = render(source);

  REQUIRE(output.find("find_package(fmt REQUIRED)") != std::string::npos);
  REQUIRE(output.find("find_package(Boost REQUIRED)") != std::string::npos);
}

TEST_CASE("compile_options inside a conditional at target scope emits inline")
{
  //
  // regression: PropertyNode statements nested inside a Conditional at target
  // scope used to be silently dropped by GraphLoweringPass. They now lower to
  // a TargetProperty directive that the CMake backend renders inline.
  //

  const std::string source = R"(
    project "app" {
      let SOME_FLAG = true

      interface "core_iface" {
        if SOME_FLAG {
          compile_options interface [ "-fsanitize=address", "-fno-omit-frame-pointer" ]
          link            interface [ "asan" ]
        }
      }
    }
  )";

  const auto output = render(source);

  REQUIRE(output.find("if(SOME_FLAG)") != std::string::npos);
  REQUIRE(output.find("target_compile_options(core_iface") != std::string::npos);
  REQUIRE(output.find("INTERFACE") != std::string::npos);
  REQUIRE(output.find("-fsanitize=address") != std::string::npos);
  REQUIRE(output.find("-fno-omit-frame-pointer") != std::string::npos);
  REQUIRE(output.find("target_link_libraries(core_iface") != std::string::npos);
  REQUIRE(output.find("asan") != std::string::npos);
  REQUIRE(output.find("endif()") != std::string::npos);

  //
  // ordering matters: the inline target_* calls must sit between the if and
  // endif braces, not after the endif.
  //

  const auto if_pos     = output.find("if(SOME_FLAG)");
  const auto endif_pos  = output.find("endif()", if_pos);
  const auto inline_pos = output.find("target_compile_options(core_iface", if_pos);

  REQUIRE(inline_pos != std::string::npos);
  REQUIRE(inline_pos < endif_pos);
}

TEST_CASE("conditional target properties respect PUBLIC/PRIVATE visibility")
{
  const std::string source = R"(
    project "app" {
      let ENABLE_WARNINGS = true

      static_library "core" {
        if ENABLE_WARNINGS {
          compile_options public  [ "-Wall" ]
          compile_options private [ "-O3" ]
          defines         public  [ "EXPORT_API" ]
          include_dirs    private [ "src/internal" ]
        }
      }
    }
  )";

  const auto output = render(source);

  REQUIRE(output.find("PUBLIC") != std::string::npos);
  REQUIRE(output.find("PRIVATE") != std::string::npos);
  REQUIRE(output.find("-Wall") != std::string::npos);
  REQUIRE(output.find("-O3") != std::string::npos);
  REQUIRE(output.find("EXPORT_API") != std::string::npos);
  REQUIRE(output.find("src/internal") != std::string::npos);

  //
  // and they must appear inside the if-block.
  //

  const auto if_pos    = output.find("if(ENABLE_WARNINGS)");
  const auto endif_pos = output.find("endif()", if_pos);

  REQUIRE(if_pos != std::string::npos);
  REQUIRE(endif_pos != std::string::npos);

  for (const auto* needle : {"-Wall", "-O3", "EXPORT_API", "src/internal"})
  {
    const auto pos = output.find(needle, if_pos);

    REQUIRE(pos != std::string::npos);
    REQUIRE(pos < endif_pos);
  }
}
