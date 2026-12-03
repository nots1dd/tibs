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
  auto result = Melon::FrontendPipeline::graph_source("raw-lower.melon", source);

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

TEST_CASE("raw blocks survive backend lowering with code intact")
{
  const std::string source = R"(
    project "demo" {
      raw cmake {
        set(PROJECT_WIDE ON)
      }

      executable "app" {
        sources ["main.cpp"]

        raw cmake {
          target_compile_options(app PRIVATE -Wall)
        }
      }
    }
  )";

  const auto output = render(source);

  REQUIRE(output.find("set(PROJECT_WIDE ON)") != std::string::npos);
  REQUIRE(output.find("target_compile_options(app PRIVATE -Wall)") != std::string::npos);
}

TEST_CASE("backend lowering keeps raw blocks from different tags separate")
{
  const std::string source = R"(
    project "demo" {
      raw cmake {
        set(ALPHA 1)
      }
      raw ninja {
        # ninja comment
        pool link_pool
      }
      raw cmake {
        set(GAMMA 3)
      }

      executable "app" {
        sources ["main.cpp"]
      }
    }
  )";

  const auto output = render(source);

  //
  // cmake output contains the cmake blocks in order, never the ninja block
  //

  const auto alpha = output.find("set(ALPHA 1)");
  const auto gamma = output.find("set(GAMMA 3)");

  REQUIRE(alpha != std::string::npos);
  REQUIRE(gamma != std::string::npos);
  REQUIRE(alpha < gamma);
  REQUIRE(output.find("link_pool") == std::string::npos);
}
