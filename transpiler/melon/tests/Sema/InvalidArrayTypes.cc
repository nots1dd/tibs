#include <catch2/catch_test_macros.hpp>

#include <Melon/CLI/FrontendPipeline.hpp>

TEST_CASE("mixed array element types fail semantic validation")
{
  const std::string source = R"(
    project "test" {

      executable "app" {

        sources [
          "main.cpp",
          true
        ]
      }
    }
  )";

  auto result = Melon::FrontendPipeline::analyze_source("mixed-array.test.melon",source);

  REQUIRE_FALSE(result.success);
  REQUIRE_FALSE(result.semantic_diagnostics.empty());
  REQUIRE(result.semantic_diagnostics[0].code == Melon::DiagnosticCode::MixedArrayElementTypes);
}
