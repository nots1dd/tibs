#include <catch2/catch_test_macros.hpp>

#include <Melon/Backend/BackendContext.hpp>
#include <Melon/Backend/BackendLoweringPass.hpp>
#include <Melon/Backend/Backends/CMakeBackend.hpp>
#include <Melon/CLI/FrontendPipeline.hpp>
#include <sstream>

TEST_CASE("cmake backend emits portable build directives")
{
  const std::string source = R"(
    project "app" {
      option enable_tests = true "Enable tests"
      let build_mode = "Debug"
      message "configuring app"

      if enable_tests {
        message "tests enabled"
      } else {
        message "tests disabled"
      }

      executable "app" {
        raw {
          set_property(TARGET app PROPERTY CXX_STANDARD 23)
        }
      }
    }
  )";

  auto result = Melon::FrontendPipeline::graph_source("directives.melon", source);

  REQUIRE(result.success);
  REQUIRE(result.semantic_diagnostics.empty());

  Melon::BackendContext backend_context;
  Melon::BackendLoweringPass lowering{backend_context};

  auto backend_graph = lowering.run(result.build_graph);

  std::stringstream stream;
  Melon::CMakeBackend backend;

  backend.emit(stream, backend_graph);

  const auto output = stream.str();

  REQUIRE(output.find("option(enable_tests \"Enable tests\" ON)") != std::string::npos);
  REQUIRE(output.find("set(build_mode Debug)") != std::string::npos);
  REQUIRE(output.find("message(STATUS \"configuring app\")") != std::string::npos);
  REQUIRE(output.find("if(enable_tests)") != std::string::npos);
  REQUIRE(output.find("message(STATUS \"tests enabled\")") != std::string::npos);
  REQUIRE(output.find("else()") != std::string::npos);
  REQUIRE(output.find("message(STATUS \"tests disabled\")") != std::string::npos);
  REQUIRE(output.find("endif()") != std::string::npos);
  REQUIRE(output.find("set_property(TARGET app PROPERTY CXX_STANDARD 23)") != std::string::npos);
}

