#include <catch2/catch_test_macros.hpp>

#include <Melon/CLI/FrontendPipeline.hpp>
#include <Melon/Graph/BuildDirective.hpp>

namespace
{

auto count_native_directives(const std::vector<Melon::BuildDirective>& directives) -> size_t
{
  size_t count = 0;
  for (const auto& directive : directives)
  {
    if (directive.kind == Melon::BuildDirectiveKind::NativeBlock)
    {
      ++count;
    }
  }
  return count;
}

} // namespace

TEST_CASE("graph lowering preserves preprocessed code for project-level raw blocks")
{
  const std::string source = R"(
    project "demo" {
      raw {
        @WS:2
            set(GLOBAL_A 1)
            set(GLOBAL_B 2)
      }
    }
  )";

  auto result = Melon::FrontendPipeline::graph_source("graph-rawblock.melon", source);

  REQUIRE(result.success);
  REQUIRE(result.semantic_diagnostics.empty());

  const auto& directives = result.build_graph.directives;
  REQUIRE(count_native_directives(directives) == 1);

  const Melon::BuildDirective* native = nullptr;
  for (const auto& directive : directives)
  {
    if (directive.kind == Melon::BuildDirectiveKind::NativeBlock)
    {
      native = &directive;
      break;
    }
  }
  REQUIRE(native != nullptr);

  //
  // @WS:2 was sticky, so both set(...) lines should be reindented to 2 spaces
  //
  REQUIRE(native->value.find("\n  set(GLOBAL_A 1)") != std::string::npos);
  REQUIRE(native->value.find("\n  set(GLOBAL_B 2)") != std::string::npos);
  REQUIRE(native->value.find("@WS") == std::string::npos);
}

TEST_CASE("graph lowering attaches target-level raw blocks to BuildTarget.native_blocks")
{
  const std::string source = R"(
    project "demo" {
      executable "app" {
        raw {
          @WS:4
              target_compile_definitions(app PRIVATE FOO=1)
          @LINT:disable C9999
              target_link_libraries(app PRIVATE m)
        }
      }
    }
  )";

  auto result = Melon::FrontendPipeline::graph_source("graph-target-rawblock.melon", source);

  REQUIRE(result.success);
  REQUIRE(result.semantic_diagnostics.empty());

  REQUIRE(result.build_graph.targets.size() == 1);
  const auto* target = result.build_graph.targets[0];
  REQUIRE(target != nullptr);

  REQUIRE(target->native_blocks.size() == 1);
  const auto& block = target->native_blocks[0];

  REQUIRE(block.find("\n    target_compile_definitions(app PRIVATE FOO=1)") !=
          std::string::npos);
  REQUIRE(block.find("# cmake-lint: disable=C9999") != std::string::npos);
  REQUIRE(block.find("\n    target_link_libraries(app PRIVATE m)") != std::string::npos);
  REQUIRE(block.find("@WS") == std::string::npos);
  REQUIRE(block.find("@LINT") == std::string::npos);
}

TEST_CASE("graph lowering preserves multiple distinct raw blocks in declaration order")
{
  const std::string source = R"(
    project "demo" {
      raw {
        set(FIRST 1)
      }
      raw {
        set(SECOND 2)
      }
      raw {
        @WS:0
            set(THIRD 3)
      }
    }
  )";

  auto result = Melon::FrontendPipeline::graph_source("graph-multi-rawblock.melon", source);

  REQUIRE(result.success);
  REQUIRE(result.semantic_diagnostics.empty());

  std::vector<std::string> native_values;
  for (const auto& directive : result.build_graph.directives)
  {
    if (directive.kind == Melon::BuildDirectiveKind::NativeBlock)
    {
      native_values.push_back(directive.value);
    }
  }

  REQUIRE(native_values.size() == 3);
  REQUIRE(native_values[0].find("set(FIRST 1)") != std::string::npos);
  REQUIRE(native_values[1].find("set(SECOND 2)") != std::string::npos);
  REQUIRE(native_values[2].find("\nset(THIRD 3)") != std::string::npos);
}
