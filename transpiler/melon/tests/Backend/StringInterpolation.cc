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

TEST_CASE("interpolated strings pass `${name}` through to CMake")
{
  const std::string source = R"(
    project "app" {
      let prefix = "/opt"

      message "configuring with ${prefix}"
    }
  )";

  const auto output = render(source);

  REQUIRE(output.find("message(STATUS \"configuring with ${prefix}\")") != std::string::npos);
}

TEST_CASE("interpolation works inside string-typed property arrays")
{
  const std::string source = R"(
    project "app" {
      let prefix = "/opt"

      executable "app" {
        sources [ "${prefix}/main.cpp" ]
        defines [ "PATH=\"${prefix}\"" ]
      }
    }
  )";

  const auto output = render(source);

  REQUIRE(output.find("${prefix}/main.cpp") != std::string::npos);
  REQUIRE(output.find("PATH=\"${prefix}\"") != std::string::npos);
}

TEST_CASE("interpolation references unresolved names emit S002")
{
  const std::string source = R"(
    project "app" {
      message "value=${nonexistent}"
    }
  )";

  auto result = Melon::FrontendPipeline::graph_source("interp.melon", source);

  REQUIRE_FALSE(result.semantic_diagnostics.empty());
  REQUIRE(result.semantic_diagnostics[0].code == Melon::DiagnosticCode::UnresolvedIdentifier);
}

TEST_CASE("filesystem validation skips paths containing interpolations")
{
  //
  // before the interpolation work, FilesystemValidationPass would resolve
  // `${prefix}` literally and complain that the directory does not exist.
  //

  const std::string source = R"(
    project "app" {
      let prefix = "/some/path"

      executable "app" {
        sources      [ "${prefix}/main.cpp" ]
        include_dirs [ "${prefix}/include" ]
      }
    }
  )";

  auto result = Melon::FrontendPipeline::graph_source("interp.melon", source);

  for (const auto& diagnostic : result.semantic_diagnostics)
  {
    REQUIRE(diagnostic.code != Melon::DiagnosticCode::MissingSourceFile);
    REQUIRE(diagnostic.code != Melon::DiagnosticCode::InvalidIncludeDirectory);
  }
}
