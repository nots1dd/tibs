#include <catch2/catch_test_macros.hpp>

#include <Melon/CLI/FrontendPipeline.hpp>

TEST_CASE("graph lowering keeps project-level raw blocks with their backend tag")
{
  const std::string source = R"(
    project "demo" {
      raw cmake {
        set(GLOBAL_A 1)
        set(GLOBAL_B 2)
      }
    }
  )";

  auto result = Melon::FrontendPipeline::graph_source("graph-rawblock.melon", source);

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

  REQUIRE(result.build_graph.raw_blocks.size() == 1);

  const auto& block = result.build_graph.raw_blocks[0];

  REQUIRE(block.backend_tag == "cmake");
  REQUIRE(block.code.find("set(GLOBAL_A 1)") != std::string::npos);
  REQUIRE(block.code.find("set(GLOBAL_B 2)") != std::string::npos);
}

TEST_CASE("graph lowering attaches target-level raw blocks to BuildTarget.native_blocks")
{
  const std::string source = R"(
    project "demo" {
      executable "app" {
        sources ["main.cpp"]

        raw cmake {
          target_compile_definitions(app PRIVATE FOO=1)
        }
      }
    }
  )";

  auto result = Melon::FrontendPipeline::graph_source("graph-target-rawblock.melon", source);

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

  REQUIRE(result.build_graph.targets.size() == 1);
  const auto* target = result.build_graph.targets[0];
  REQUIRE(target != nullptr);

  REQUIRE(target->native_blocks.size() == 1);
  REQUIRE(target->native_blocks[0].backend_tag == "cmake");
  REQUIRE(target->native_blocks[0].code.find("target_compile_definitions(app PRIVATE FOO=1)") !=
          std::string::npos);
}

TEST_CASE("graph lowering preserves multiple raw blocks in declaration order, all tags")
{
  const std::string source = R"(
    project "demo" {
      raw cmake {
        set(FIRST 1)
      }
      raw ninja {
        # ninja-only pool
        pool heavy
      }
      raw cmake {
        set(THIRD 3)
      }
    }
  )";

  auto result = Melon::FrontendPipeline::graph_source("graph-multi-rawblock.melon", source);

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

  REQUIRE(result.build_graph.raw_blocks.size() == 3);
  REQUIRE(result.build_graph.raw_blocks[0].code.find("set(FIRST 1)") != std::string::npos);
  REQUIRE(result.build_graph.raw_blocks[1].backend_tag == "ninja");
  REQUIRE(result.build_graph.raw_blocks[1].code.find("pool heavy") != std::string::npos);
  REQUIRE(result.build_graph.raw_blocks[2].code.find("set(THIRD 3)") != std::string::npos);
}
