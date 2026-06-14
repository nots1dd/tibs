#include <catch2/catch_test_macros.hpp>

#include <Melon/Backend/BackendContext.hpp>
#include <Melon/Backend/BackendLoweringPass.hpp>
#include <Melon/Backend/Backends/CMakeBackend.hpp>
#include <Melon/CLI/FrontendPipeline.hpp>
#include <sstream>

TEST_CASE("cmake backend emits target native raw blocks")
{
  const std::string source = R"(
    project "app" {
      executable "app" {
        raw {
          find_package(Threads REQUIRED)
          set(APP_FEATURE ON)
          option(APP_VERBOSE "Verbose app" OFF)
          include(GNUInstallDirs)
          message(STATUS "${CMAKE_CXX_COMPILER_ID}")
        }
      }
    }
  )";

  auto result = Melon::FrontendPipeline::graph_source("native-raw.melon", source);

  REQUIRE(result.success);
  REQUIRE(result.semantic_diagnostics.empty());

  Melon::BackendContext backend_context;
  Melon::BackendLoweringPass lowering{backend_context};

  auto backend_graph = lowering.run(result.build_graph);

  std::stringstream stream;

  Melon::CMakeBackend backend;

  backend.emit(stream, backend_graph);

  const auto output = stream.str();

  REQUIRE(output.find("find_package(Threads REQUIRED)") != std::string::npos);
  REQUIRE(output.find("set(APP_FEATURE ON)") != std::string::npos);
  REQUIRE(output.find("option(APP_VERBOSE \"Verbose app\" OFF)") != std::string::npos);
  REQUIRE(output.find("include(GNUInstallDirs)") != std::string::npos);
  REQUIRE(output.find("message(STATUS \"${CMAKE_CXX_COMPILER_ID}\")") != std::string::npos);
}

TEST_CASE("cmake backend honours @WS, @FORMAT and @LINT directives in raw blocks")
{
  const std::string source = R"(
    project "app" {
      raw {
        @WS:2
            set(WS_DEMO on)
        @FORMAT:off
            set(messy   thing)
        @FORMAT:on
        @LINT:disable C0301
            set(LINT_DEMO ok)
      }
    }
  )";

  auto result = Melon::FrontendPipeline::graph_source("directives.melon", source);

  REQUIRE(result.success);
  REQUIRE(result.semantic_diagnostics.empty());

  Melon::BackendContext      backend_context;
  Melon::BackendLoweringPass lowering{backend_context};

  auto backend_graph = lowering.run(result.build_graph);

  std::stringstream stream;

  Melon::CMakeBackend backend;

  backend.emit(stream, backend_graph);

  const auto output = stream.str();

  //
  // @WS:2 is sticky, so every set(...) line inside the block should
  // have exactly two leading spaces.
  //
  REQUIRE(output.find("\n  set(WS_DEMO on)") != std::string::npos);
  REQUIRE(output.find("\n  set(messy   thing)") != std::string::npos);
  REQUIRE(output.find("\n  set(LINT_DEMO ok)") != std::string::npos);

  REQUIRE(output.find("# cmake-format: off") != std::string::npos);
  REQUIRE(output.find("# cmake-format: on") != std::string::npos);
  REQUIRE(output.find("# cmake-lint: disable=C0301") != std::string::npos);
  REQUIRE(output.find("@WS") == std::string::npos);
  REQUIRE(output.find("@FORMAT") == std::string::npos);
  REQUIRE(output.find("@LINT") == std::string::npos);
}

TEST_CASE("@WS:off mid-block restores verbatim indentation for subsequent lines")
{
  const std::string source = R"(
    project "app" {
      raw {
        @WS:0
            set(A 1)
            set(B 2)
        @WS:off
            set(C 3)
      }
    }
  )";

  auto result = Melon::FrontendPipeline::graph_source("ws-off.melon", source);

  REQUIRE(result.success);
  REQUIRE(result.semantic_diagnostics.empty());

  Melon::BackendContext      backend_context;
  Melon::BackendLoweringPass lowering{backend_context};

  auto backend_graph = lowering.run(result.build_graph);

  std::stringstream   stream;
  Melon::CMakeBackend backend;
  backend.emit(stream, backend_graph);

  const auto output = stream.str();

  REQUIRE(output.find("\nset(A 1)") != std::string::npos);
  REQUIRE(output.find("\nset(B 2)") != std::string::npos);
  REQUIRE(output.find("            set(C 3)") != std::string::npos);
}

