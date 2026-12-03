#include <catch2/catch_test_macros.hpp>

#include <Melon/CLI/FrontendPipeline.hpp>

TEST_CASE("target statements without a project block produce one structural error, not a cascade")
{
  //
  // regression: running melon on a subdir child file used to emit a storm of
  // S002 unresolved-identifier errors (every name lives in the root file)
  // before the S021 structure error even appeared. The structure check now
  // runs first and stops semantic analysis.
  //

  const std::string source = R"(
    executable "app" {
      deps [core, catch2]
    }
  )";

  auto result = Melon::FrontendPipeline::analyze_source("child-like.melon", source);

  REQUIRE_FALSE(result.success);
  REQUIRE(result.semantic_diagnostics.size() == 1);
  REQUIRE(result.semantic_diagnostics[0].code ==
          Melon::DiagnosticCode::ProjectFileStructure);
  REQUIRE(result.semantic_diagnostics[0].help.has_value());
  REQUIRE(result.semantic_diagnostics[0].help->find("root melon.build") != std::string::npos);
}

TEST_CASE("a file with no statements at all gets the generic structure error")
{
  auto result = Melon::FrontendPipeline::analyze_source("empty.melon", "\n// nothing here\n");

  REQUIRE_FALSE(result.success);
  REQUIRE(result.semantic_diagnostics.size() == 1);
  REQUIRE(result.semantic_diagnostics[0].code ==
          Melon::DiagnosticCode::ProjectFileStructure);
}

TEST_CASE("a child-shaped file stops before graph lowering entirely")
{
  const std::string source = R"(
    executable "app" {
      sources ["main.cpp"]
    }
  )";

  auto result = Melon::FrontendPipeline::graph_source("child-graph.melon", source);

  REQUIRE_FALSE(result.success);
  REQUIRE(result.build_graph.targets.empty());
}
