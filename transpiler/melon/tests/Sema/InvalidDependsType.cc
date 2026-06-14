#include <catch2/catch_test_macros.hpp>

#include <Melon/CLI/FrontendPipeline.hpp>

TEST_CASE("depends rejects string elements")
{
  const std::string source = R"(
    project "test" {

      executable "app" {

        depends [
          "core"
        ]
      }

      executable "core" {}
    }
  )";

  auto result = Melon::FrontendPipeline::analyze_source("depends-property-type.test.melon", source);

  REQUIRE_FALSE(result.success);
  REQUIRE_FALSE(result.semantic_diagnostics.empty());
  REQUIRE(result.semantic_diagnostics[0].code == Melon::DiagnosticCode::InvalidPropertyType);
}
