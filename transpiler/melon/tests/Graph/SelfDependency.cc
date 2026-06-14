#include <catch2/catch_test_macros.hpp>

#include <Melon/CLI/FrontendPipeline.hpp>

TEST_CASE("self dependency emits diagnostic")
{
  const std::string source = R"(
    project "test" {

      executable "app" {

        depends [
          app
        ]
      }
    }
  )";

  auto result = Melon::FrontendPipeline::graph_source("self-dep-diagnostic.test.melon", source);

  REQUIRE_FALSE(result.success);
  REQUIRE_FALSE(result.semantic_diagnostics.empty());
  REQUIRE(result.semantic_diagnostics[0].code == Melon::DiagnosticCode::SelfDependency);
}
