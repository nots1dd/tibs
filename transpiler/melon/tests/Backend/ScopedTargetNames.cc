#include <catch2/catch_test_macros.hpp>

#include <Melon/Backend/BackendContext.hpp>
#include <Melon/Backend/BackendLoweringPass.hpp>
#include <Melon/Backend/Backends/CMakeBackend.hpp>
#include <Melon/CLI/FrontendPipeline.hpp>
#include <sstream>

TEST_CASE("backend emission qualifies same target names in different namespaces")
{
  const std::string source = R"(
    project "app" {
      namespace one {
        executable "app" {}
      }

      namespace two {
        executable "app" {
          depends [
            one::app
          ]
        }
      }
    }
  )";

  auto result = Melon::FrontendPipeline::graph_source("scoped-targets.melon", source);

  REQUIRE(result.success);
  REQUIRE(result.semantic_diagnostics.empty());

  Melon::BackendContext backend_context;
  Melon::BackendLoweringPass lowering{backend_context};

  auto backend_graph = lowering.run(result.build_graph);

  std::stringstream stream;

  Melon::CMakeBackend backend;

  backend.emit(stream, backend_graph);

  const auto output = stream.str();

  REQUIRE(output.find("add_executable(one__app") != std::string::npos);
  REQUIRE(output.find("add_executable(two__app") != std::string::npos);
  REQUIRE(output.find("target_link_libraries(two__app") != std::string::npos);
  REQUIRE(output.find("        one__app") != std::string::npos);
}

