#include <catch2/catch_test_macros.hpp>

#include <Melon/Backend/BackendContext.hpp>
#include <Melon/Backend/BackendLoweringPass.hpp>
#include <Melon/Backend/Backends/CMakeBackend.hpp>
#include <Melon/CLI/FrontendPipeline.hpp>
#include <sstream>

TEST_CASE("resolve mode: configure-time statements leave the emitted file flat")
{
  const std::string source = R"(
    project "app" {
      option enable_tests : bool = true "Enable tests"
      let build_mode = "Debug"
      message "configuring app"

      if enable_tests {
        executable "app" {
          sources ["main.cpp"]

          raw cmake {
            set_property(TARGET app PROPERTY CXX_STANDARD 23)
          }
        }
      } else {
        executable "other" {
          sources ["other.cpp"]
        }
      }
    }
  )";

  auto result = Melon::FrontendPipeline::graph_source("directives.melon", source);

  //
  // on-disk sources do not exist in these tests, so filesystem validation
  // may emit G003/G005; every other error is a real failure.
  //

  for (const auto& diagnostic : result.semantic_diagnostics)
  {
    if (diagnostic.severity == Melon::DiagnosticSeverity::Error &&
        diagnostic.code != Melon::DiagnosticCode::MissingSourceFile &&
        diagnostic.code != Melon::DiagnosticCode::InvalidIncludeDirectory)
    {
      FAIL("unexpected error diagnostic");
    }
  }

  //
  // transpile-time messages land on the graph, not in the output
  //

  REQUIRE(result.build_graph.messages.size() == 1);
  REQUIRE(result.build_graph.messages[0] == "configuring app");

  Melon::BackendContext      backend_context;
  Melon::BackendLoweringPass lowering{backend_context};

  auto backend_graph = lowering.run(result.build_graph);

  std::stringstream   stream;
  Melon::CMakeBackend backend;

  backend.emit(stream, backend_graph);

  const auto output = stream.str();

  //
  // no configure-time control flow survives: no option(), no set() of melon
  // variables, no message(), no if()/endif()
  //

  REQUIRE(output.find("option(") == std::string::npos);
  REQUIRE(output.find("set(build_mode") == std::string::npos);
  REQUIRE(output.find("message(STATUS \"configuring app\")") == std::string::npos);
  REQUIRE(output.find("if(") == std::string::npos);

  //
  // only the taken branch's target is emitted, with its raw block
  //

  REQUIRE(output.find("add_executable(app") != std::string::npos);
  REQUIRE(output.find("add_executable(other") == std::string::npos);
  REQUIRE(output.find("set_property(TARGET app PROPERTY CXX_STANDARD 23)") != std::string::npos);
}
