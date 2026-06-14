#include <catch2/catch_test_macros.hpp>

#include <Melon/CLI/FrontendPipeline.hpp>

TEST_CASE("invalid backend target name emits diagnostic")
{
  const std::string source = R"(
    project "test" {

      executable "123-invalid" {
      }
    }
  )";

  auto result = Melon::FrontendPipeline::backend_source("invalid-target.melon", source);

  REQUIRE_FALSE(result.success);

  REQUIRE_FALSE(result.semantic_diagnostics.empty());

  REQUIRE(result.semantic_diagnostics[0].code == Melon::DiagnosticCode::InvalidBackendTargetName);
}
