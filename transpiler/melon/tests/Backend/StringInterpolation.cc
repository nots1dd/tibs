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
  auto result = Melon::FrontendPipeline::graph_source("interp.melon", source);

  //
  // sources do not exist on disk here; tolerate the filesystem checks and
  // fail on every other error.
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

TEST_CASE("interpolation resolves at transpile time against let values")
{
  const std::string source = R"(
    project "app" {
      let prefix = "/opt"

      executable "app" {
        defines [ "PREFIX=\"${prefix}\"" ]
      }
    }
  )";

  const auto output = render(source);

  //
  // no ${...} survives into the emitted file
  //

  REQUIRE(output.find("PATH") == std::string::npos);
  REQUIRE(output.find("PREFIX=\"/opt\"") != std::string::npos);
  REQUIRE(output.find("${prefix}") == std::string::npos);
}

TEST_CASE("project attributes interpolate")
{
  const std::string source = R"(
    project "app" {
      version "1.2.3"

      executable "app" {
        defines [ "APP_VERSION=\"${project.version}\"" ]
      }
    }
  )";

  const auto output = render(source);

  REQUIRE(output.find("APP_VERSION=\"1.2.3\"") != std::string::npos);
}

TEST_CASE("interpolation of unresolved names is a hard S002 error")
{
  const std::string source = R"(
    project "app" {
      executable "app" {
        defines [ "VALUE=${nonexistent}" ]
      }
    }
  )";

  auto result = Melon::FrontendPipeline::graph_source("interp.melon", source);

  REQUIRE_FALSE(result.success);
  REQUIRE_FALSE(result.semantic_diagnostics.empty());
  REQUIRE(result.semantic_diagnostics[0].code == Melon::DiagnosticCode::UnresolvedIdentifier);
}

TEST_CASE("escaped \\$ produces a literal dollar without interpolation")
{
  const std::string source = R"(
    project "app" {
      executable "app" {
        defines [ "RAW=\"\${LITERAL}\"" ]
      }
    }
  )";

  const auto output = render(source);

  REQUIRE(output.find("RAW=\"${LITERAL}\"") != std::string::npos);
}
