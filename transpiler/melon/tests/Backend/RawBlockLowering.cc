#include <catch2/catch_test_macros.hpp>

#include <Melon/Backend/BackendContext.hpp>
#include <Melon/Backend/BackendLoweringPass.hpp>
#include <Melon/CLI/FrontendPipeline.hpp>
#include <Melon/Graph/BuildDirective.hpp>

namespace
{

auto find_native_value(const std::vector<Melon::BuildDirective>& directives)
  -> const std::string*
{
  for (const auto& directive : directives)
  {
    if (directive.kind == Melon::BuildDirectiveKind::NativeBlock)
    {
      return &directive.value;
    }
  }
  return nullptr;
}

} // namespace

TEST_CASE("backend lowering carries project-level raw blocks across the boundary")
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

  auto result = Melon::FrontendPipeline::graph_source("backend-rawblock.melon", source);
  REQUIRE(result.success);

  Melon::BackendContext      backend_context;
  Melon::BackendLoweringPass lowering{backend_context};
  auto                       backend_graph = lowering.run(result.build_graph);

  REQUIRE(backend_graph.project_name == "demo");

  const auto* graph_value   = find_native_value(result.build_graph.directives);
  const auto* backend_value = find_native_value(backend_graph.directives);

  REQUIRE(graph_value != nullptr);
  REQUIRE(backend_value != nullptr);

  //
  // backend lowering should pass project-level directives through verbatim
  //
  REQUIRE(*backend_value == *graph_value);
  REQUIRE(backend_value->find("\n  set(GLOBAL_A 1)") != std::string::npos);
  REQUIRE(backend_value->find("\n  set(GLOBAL_B 2)") != std::string::npos);
}

TEST_CASE("backend lowering copies target-level native_blocks unchanged")
{
  const std::string source = R"(
    project "demo" {
      executable "app" {
        raw {
          @WS:4
              target_compile_definitions(app PRIVATE FOO=1)
        }
        raw {
          set(SECOND_BLOCK on)
        }
      }
    }
  )";

  auto result = Melon::FrontendPipeline::graph_source("backend-target-rawblock.melon", source);
  REQUIRE(result.success);

  Melon::BackendContext      backend_context;
  Melon::BackendLoweringPass lowering{backend_context};
  auto                       backend_graph = lowering.run(result.build_graph);

  REQUIRE(backend_graph.targets.size() == 1);
  const auto* backend_target = backend_graph.targets[0];
  REQUIRE(backend_target != nullptr);

  REQUIRE(backend_target->native_blocks.size() == 2);

  //
  // pre-lowering and post-lowering vectors should be identical strings
  //
  const auto* graph_target = result.build_graph.targets[0];
  REQUIRE(backend_target->native_blocks == graph_target->native_blocks);

  REQUIRE(backend_target->native_blocks[0].find(
            "\n    target_compile_definitions(app PRIVATE FOO=1)") != std::string::npos);
  REQUIRE(backend_target->native_blocks[1].find("set(SECOND_BLOCK on)") != std::string::npos);
}

TEST_CASE("backend lowering preserves declaration order of multiple raw blocks")
{
  const std::string source = R"(
    project "demo" {
      raw { set(ALPHA 1) }
      raw { set(BETA 2) }
      raw { set(GAMMA 3) }
    }
  )";

  auto result = Melon::FrontendPipeline::graph_source("backend-multi-rawblock.melon", source);
  REQUIRE(result.success);

  Melon::BackendContext      backend_context;
  Melon::BackendLoweringPass lowering{backend_context};
  auto                       backend_graph = lowering.run(result.build_graph);

  std::vector<std::string> native_values;
  for (const auto& directive : backend_graph.directives)
  {
    if (directive.kind == Melon::BuildDirectiveKind::NativeBlock)
    {
      native_values.push_back(directive.value);
    }
  }

  REQUIRE(native_values.size() == 3);
  REQUIRE(native_values[0].find("set(ALPHA 1)") != std::string::npos);
  REQUIRE(native_values[1].find("set(BETA 2)") != std::string::npos);
  REQUIRE(native_values[2].find("set(GAMMA 3)") != std::string::npos);
}
