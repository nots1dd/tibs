#include <catch2/catch_test_macros.hpp>

#include <Melon/CLI/FrontendPipeline.hpp>

TEST_CASE("backend detects empty source list")
{
  const std::string source = R"(
    project "test" {

      executable "app" {
      }
    }
  )";

  auto result = Melon::FrontendPipeline::backend_source("empty-sources.melon", source);

  REQUIRE_FALSE(result.success);

  REQUIRE_FALSE(result.semantic_diagnostics.empty());

  REQUIRE(result.semantic_diagnostics[0].code == Melon::DiagnosticCode::InvalidBackendState);
}
