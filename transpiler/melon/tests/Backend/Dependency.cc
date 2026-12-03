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
  auto result = Melon::FrontendPipeline::graph_source("dep.melon", source);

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

  Melon::BackendContext      backend_context;
  Melon::BackendLoweringPass lowering{backend_context};

  auto backend_graph = lowering.run(result.build_graph);

  std::stringstream   stream;
  Melon::CMakeBackend backend;

  backend.emit(stream, backend_graph);

  return stream.str();
}

} // namespace

TEST_CASE("bare dependency emits find_package REQUIRED")
{
  const std::string source = R"(
    project "app" {
      dependency "fmt"
    }
  )";

  const auto output = render(source);

  REQUIRE(output.find("find_package(fmt REQUIRED)") != std::string::npos);
}

TEST_CASE("dependency version and components forward to find_package")
{
  const std::string source = R"(
    project "app" {
      dependency "Boost" {
        version    ">=1.80"
        components ["filesystem", "system"]
      }
    }
  )";

  const auto output = render(source);

  REQUIRE(output.find("find_package(Boost 1.80 REQUIRED COMPONENTS filesystem system)") !=
          std::string::npos);
}

TEST_CASE("default links follow the name::name convention")
{
  const std::string source = R"(
    project "app" {
      dependency "fmt"

      executable "app" {
        sources ["main.cpp"]
        deps [fmt]
      }
    }
  )";

  const auto output = render(source);

  REQUIRE(output.find("target_link_libraries(app") != std::string::npos);
  REQUIRE(output.find("fmt::fmt") != std::string::npos);
}
