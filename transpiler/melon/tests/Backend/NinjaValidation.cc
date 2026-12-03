#include <catch2/catch_test_macros.hpp>

#include <Melon/CLI/FrontendPipeline.hpp>

namespace
{

auto run_ninja(const std::string& source)
{
  return Melon::FrontendPipeline::backend_source("ninja-validation.melon", source, "ninja");
}

} // namespace

TEST_CASE("resolve mode: options, lets, messages and conditionals produce no diagnostics")
{
  const std::string source = R"(
    project "demo" {
      option enable_x : bool = true "x"
      let mode = "debug"
      message "configuring"

      if enable_x {
        executable "app" {
          }
      }
    }
  )";

  auto result = run_ninja(source);

  for (const auto& diagnostic : result.semantic_diagnostics)
  {
    if (diagnostic.severity == Melon::DiagnosticSeverity::Error &&
        diagnostic.code != Melon::DiagnosticCode::MissingSourceFile &&
        diagnostic.code != Melon::DiagnosticCode::InvalidIncludeDirectory)
    {
      FAIL("unexpected error diagnostic");
    }
  }
}

TEST_CASE("raw blocks tagged for other backends are ignored silently")
{
  const std::string source = R"(
    project "demo" {
      raw cmake {
        set(FOO bar)
      }

      executable "app" {
      }
    }
  )";

  auto result = run_ninja(source);

  for (const auto& diagnostic : result.semantic_diagnostics)
  {
    REQUIRE(diagnostic.code != Melon::DiagnosticCode::UnsupportedBackendFeature);
  }
}

TEST_CASE("a required system dependency missing from pkg-config is a hard error")
{
  const std::string source = R"(
    project "demo" {
      dependency "definitely-not-a-real-package-xyz"

      executable "app" {
        deps [ definitely_not_a_real_package_xyz ]
      }
    }
  )";

  auto result = run_ninja(source);

  REQUIRE_FALSE(result.success);

  bool found = false;

  for (const auto& diagnostic : result.semantic_diagnostics)
  {
    if (diagnostic.code == Melon::DiagnosticCode::DependencyUnavailable)
    {
      found = true;
      break;
    }
  }

  REQUIRE(found);
}

TEST_CASE("an optional missing dependency is not an error")
{
  const std::string source = R"(
    project "demo" {
      dependency "definitely-not-a-real-package-xyz" {
        required false
      }

      executable "app" {
      }
    }
  )";

  auto result = run_ninja(source);

  for (const auto& diagnostic : result.semantic_diagnostics)
  {
    REQUIRE(diagnostic.code != Melon::DiagnosticCode::DependencyUnavailable);
  }
}
