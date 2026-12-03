#include <catch2/catch_test_macros.hpp>

#include <Melon/CLI/FrontendPipeline.hpp>

TEST_CASE("deps accepts string elements (raw system libraries)")
{
  const std::string source = R"(
    project "test" {

      executable "app" {

        deps [
          "core"
        ]
      }

      executable "core" {}
    }
  )";

  auto result =
    Melon::FrontendPipeline::analyze_source("deps-string-element.test.melon", source);

  //
  // v2: strings in deps are raw system library names — no longer a type
  // error.
  //

  REQUIRE(result.semantic_diagnostics.empty());
}

TEST_CASE("deps rejects non-identifier non-string elements")
{
  const std::string source = R"(
    project "test" {

      executable "app" {

        deps [
          42
        ]
      }
    }
  )";

  auto result =
    Melon::FrontendPipeline::analyze_source("deps-invalid-element.test.melon", source);

  REQUIRE_FALSE(result.success);
  REQUIRE_FALSE(result.semantic_diagnostics.empty());
  REQUIRE(result.semantic_diagnostics[0].code == Melon::DiagnosticCode::InvalidPropertyType);
}
