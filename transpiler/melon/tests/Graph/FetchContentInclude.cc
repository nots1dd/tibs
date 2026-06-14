#include <catch2/catch_test_macros.hpp>

#include <Melon/CLI/FrontendPipeline.hpp>
#include <Melon/Graph/BuildDirective.hpp>

namespace
{

auto find_directive(const std::vector<Melon::BuildDirective>& directives, Melon::BuildDirectiveKind kind)
  -> const Melon::BuildDirective*
{
  for (const auto& directive : directives)
  {
    if (directive.kind == kind)
    {
      return &directive;
    }
  }

  return nullptr;
}

} // namespace

TEST_CASE("graph lowering produces an Include directive at project scope")
{
  const std::string source = R"(
    project "app" {
      include "cmake/Sanitizers.cmake"
    }
  )";

  auto result = Melon::FrontendPipeline::graph_source("include.melon", source);

  REQUIRE(result.success);
  REQUIRE(result.semantic_diagnostics.empty());

  const auto* directive =
    find_directive(result.build_graph.directives, Melon::BuildDirectiveKind::Include);

  REQUIRE(directive != nullptr);
  REQUIRE(directive->value == "cmake/Sanitizers.cmake");
}

TEST_CASE("graph lowering produces a FetchContent directive with arguments")
{
  const std::string source = R"(
    project "app" {
      fetch_content fmt {
        url "https://github.com/fmtlib/fmt.git"
        tag "10.2.1"
      }
    }
  )";

  auto result = Melon::FrontendPipeline::graph_source("fetch.melon", source);

  REQUIRE(result.success);
  REQUIRE(result.semantic_diagnostics.empty());

  const auto* directive =
    find_directive(result.build_graph.directives, Melon::BuildDirectiveKind::FetchContent);

  REQUIRE(directive != nullptr);
  REQUIRE(directive->name == "fmt");
  REQUIRE(directive->arguments.size() == 2);

  REQUIRE(directive->arguments[0].key == "url");
  REQUIRE(directive->arguments[0].value == "https://github.com/fmtlib/fmt.git");

  REQUIRE(directive->arguments[1].key == "tag");
  REQUIRE(directive->arguments[1].value == "10.2.1");
}

TEST_CASE("graph lowering attaches include/fetch_content to enclosing target")
{
  const std::string source = R"(
    project "app" {
      executable "app" {
        include "target/extra.cmake"
        fetch_content json {
          url "https://github.com/nlohmann/json.git"
          tag "v3.11.3"
        }
      }
    }
  )";

  auto result = Melon::FrontendPipeline::graph_source("target-scope.melon", source);

  REQUIRE(result.success);
  REQUIRE(result.semantic_diagnostics.empty());
  REQUIRE(result.build_graph.targets.size() == 1);

  const auto* target = result.build_graph.targets[0];
  REQUIRE(target != nullptr);

  const auto* include = find_directive(target->directives, Melon::BuildDirectiveKind::Include);
  REQUIRE(include != nullptr);
  REQUIRE(include->value == "target/extra.cmake");

  const auto* fetch = find_directive(target->directives, Melon::BuildDirectiveKind::FetchContent);
  REQUIRE(fetch != nullptr);
  REQUIRE(fetch->name == "json");
  REQUIRE(fetch->arguments.size() == 2);
}
