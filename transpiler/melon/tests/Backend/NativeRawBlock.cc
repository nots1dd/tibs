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
  auto result = Melon::FrontendPipeline::graph_source("raw.melon", source);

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

TEST_CASE("cmake backend emits cmake-tagged raw blocks verbatim, dedented")
{
  const std::string source = R"(
    project "app" {
      executable "app" {
        sources ["main.cpp"]

        raw cmake {
          # cmake-format: off
          set(VERY   ALIGNED)
          set(OTHER  HERE)
          # cmake-format: on
        }
      }
    }
  )";

  const auto output = render(source);

  //
  // formatter pragmas are ordinary comments — written literally, emitted
  // literally. The block is dedented to its shallowest line.
  //

  REQUIRE(output.find("# cmake-format: off") != std::string::npos);
  REQUIRE(output.find("# cmake-format: on") != std::string::npos);
  REQUIRE(output.find("\nset(VERY   ALIGNED)\n") != std::string::npos);
  REQUIRE(output.find("\nset(OTHER  HERE)\n") != std::string::npos);
}

TEST_CASE("cmake backend skips raw blocks tagged for other backends")
{
  const std::string source = R"(
    project "app" {
      executable "app" {
        sources ["main.cpp"]
      }

      raw ninja {
        pool link_pool
          depth = 2
      }
    }
  )";

  const auto output = render(source);

  REQUIRE(output.find("link_pool") == std::string::npos);
}

TEST_CASE("raw blocks can be disabled by configure-time conditions")
{
  const std::string source = R"(
    project "app" {
      option enable_cpack : bool = false "CPack"

      if enable_cpack {
        raw cmake {
          include(CPack)
        }
      }

      executable "app" {
        sources ["main.cpp"]
      }
    }
  )";

  const auto output = render(source);

  REQUIRE(output.find("CPack") == std::string::npos);
}
