#include <catch2/catch_test_macros.hpp>

#include <Melon/CLI/FrontendPipeline.hpp>

TEST_CASE("system dependency lowers into the graph with a probe result")
{
  const std::string source = R"(
    project "demo" {
      dependency "definitely-not-a-real-package-xyz"

      executable "app" {
        sources ["main.cpp"]
        deps [definitely_not_a_real_package_xyz]
      }
    }
  )";

  auto result = Melon::FrontendPipeline::graph_source("graph-dep.melon", source);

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

  REQUIRE(result.build_graph.dependencies.size() == 1);
  REQUIRE(result.build_graph.dependencies[0]->package ==
          "definitely-not-a-real-package-xyz");
  REQUIRE_FALSE(result.build_graph.dependencies[0]->found);

  REQUIRE(result.build_graph.targets.size() == 1);
  REQUIRE(result.build_graph.targets[0]->external_dependencies.size() == 1);
}

TEST_CASE("dep.found gates conditional statements at transpile time")
{
  const std::string source = R"(
    project "demo" {
      dependency "definitely-not-a-real-package-xyz" {
        required false
      }

      if definitely_not_a_real_package_xyz.found {
        executable "with_dep" { sources ["with.cpp"] }
      } else {
        executable "without_dep" { sources ["without.cpp"] }
      }
    }
  )";

  auto result = Melon::FrontendPipeline::graph_source("graph-dep-found.melon", source);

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
  REQUIRE(result.build_graph.targets[0]->name.view() == "without_dep");
}

TEST_CASE("url-based fetch is rejected with G008 (git only in v2)")
{
  const std::string source = R"(
    project "demo" {
      dependency "archive_dep" {
        fetch {
          url  "https://example.com/archive.tar.gz"
          hash "deadbeef"
        }
      }
    }
  )";

  auto result = Melon::FrontendPipeline::graph_source("graph-dep-url.melon", source);

  REQUIRE_FALSE(result.success);

  bool found = false;

  for (const auto& diagnostic : result.semantic_diagnostics)
  {
    if (diagnostic.code == Melon::DiagnosticCode::FetchFailed)
    {
      found = true;
      break;
    }
  }

  REQUIRE(found);
}

TEST_CASE("-D overrides reconfigure options")
{
  const std::string source = R"(
    project "demo" {
      option enabled : bool = true "E"

      if enabled {
        executable "on" { sources ["on.cpp"] }
      } else {
        executable "off" { sources ["off.cpp"] }
      }
    }
  )";

  Melon::ConfigureSettings settings;

  settings.option_overrides.emplace_back("enabled", "false");

  auto result =
    Melon::FrontendPipeline::graph_source("graph-override.melon", source, settings);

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
  REQUIRE(result.build_graph.targets[0]->name.view() == "off");
}

TEST_CASE("unknown -D override is a C002 error")
{
  const std::string source = R"(
    project "demo" {
      executable "app" { sources ["main.cpp"] }
    }
  )";

  Melon::ConfigureSettings settings;

  settings.option_overrides.emplace_back("nope", "1");

  auto result =
    Melon::FrontendPipeline::graph_source("graph-override-unknown.melon", source, settings);

  REQUIRE_FALSE(result.success);

  bool found = false;

  for (const auto& diagnostic : result.semantic_diagnostics)
  {
    if (diagnostic.code == Melon::DiagnosticCode::UnknownOptionOverride)
    {
      found = true;
      break;
    }
  }

  REQUIRE(found);
}
