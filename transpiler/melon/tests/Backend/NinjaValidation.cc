#include <catch2/catch_test_macros.hpp>

#include <Melon/Backend/BackendContext.hpp>
#include <Melon/Backend/BackendLoweringPass.hpp>
#include <Melon/Backend/Passes/NinjaValidationPass.hpp>
#include <Melon/CLI/FrontendPipeline.hpp>

namespace
{

//
// helper: parse + lower up to the BackendGraph stage, then run the Ninja
// validation pass and return its diagnostics. We do not go through
// FrontendPipeline::backend here so the test exercises the pass directly
// without entangling cmake validation.
//

auto validate(const std::string& source) -> std::vector<Melon::Diagnostic>
{
  auto result = Melon::FrontendPipeline::graph_source("ninja-validation.melon", source);

  REQUIRE(result.build_graph.targets.size() >= 1);

  Melon::BackendContext      backend_context;
  Melon::BackendLoweringPass lowering{backend_context};

  auto backend_graph = lowering.run(result.build_graph);

  Melon::NinjaValidationPass pass;

  pass.run(backend_graph);

  return pass.diagnostics();
}

} // namespace

TEST_CASE("NinjaValidationPass flags project-scope options")
{
  const auto diagnostics = validate(R"(
    project "demo" {
      option ENABLE = true "demo"

      executable "app" { sources [ "src/main.cpp" ] }
    }
  )");

  REQUIRE(diagnostics.size() == 1);
  REQUIRE(diagnostics[0].code == Melon::DiagnosticCode::UnsupportedBackendFeature);
  REQUIRE(diagnostics[0].severity == Melon::DiagnosticSeverity::Warning);
  REQUIRE(diagnostics[0].labels[0].message.find("option ENABLE") != std::string::npos);
}

TEST_CASE("NinjaValidationPass flags every project-scope directive type")
{
  const auto diagnostics = validate(R"(
    project "demo" {
      option ENABLE_X = true "x"
      let some_var = "y"
      message "hi"
      package "fmt"
      include "extra.cmake"

      raw {
        set(CMAKE_FOO bar)
      }

      executable "app" { sources [ "src/main.cpp" ] }
    }
  )");

  REQUIRE(diagnostics.size() == 6);

  for (const auto& diagnostic : diagnostics)
  {
    REQUIRE(diagnostic.code == Melon::DiagnosticCode::UnsupportedBackendFeature);
    REQUIRE(diagnostic.severity == Melon::DiagnosticSeverity::Warning);
  }
}

TEST_CASE("NinjaValidationPass flags raw blocks attached to targets")
{
  const auto diagnostics = validate(R"(
    project "demo" {
      executable "app" {
        sources [ "src/main.cpp" ]

        raw {
          set_property(TARGET app PROPERTY FOO bar)
        }

        raw {
          install(TARGETS app)
        }
      }
    }
  )");

  //
  // two raw blocks on app: two diagnostics.
  //

  REQUIRE(diagnostics.size() == 2);

  for (const auto& diagnostic : diagnostics)
  {
    REQUIRE(diagnostic.labels[0].message.find("raw block") != std::string::npos);
  }
}

TEST_CASE("NinjaValidationPass flags conditional target properties")
{
  const auto diagnostics = validate(R"(
    project "demo" {
      let ENABLE = true

      executable "app" {
        sources [ "src/main.cpp" ]

        if ENABLE {
          compile_options [ "-Wall" ]
        }
      }
    }
  )");

  //
  // the `let` declaration is one B003, and the TargetProperty inside the if
  // body is another. Both originate from constructs Ninja cannot express.
  //

  REQUIRE(diagnostics.size() >= 2);

  bool found_target_property = false;

  for (const auto& diagnostic : diagnostics)
  {
    if (diagnostic.labels[0].message.find("conditional target property") != std::string::npos)
    {
      found_target_property = true;
    }
  }

  REQUIRE(found_target_property);
}

TEST_CASE("NinjaValidationPass passes a clean target without complaint")
{
  const auto diagnostics = validate(R"(
    project "demo" {
      static_library "core" {
        sources [ "src/core.cpp" ]
        compile_options public [ "-Wall" ]
        cpp_standard 23
      }

      executable "app" {
        sources [ "src/main.cpp" ]
        depends [ core ]
        link    [ "pthread" ]
        aliases [ "Demo::app" ]
      }
    }
  )");

  REQUIRE(diagnostics.empty());
}

TEST_CASE("NinjaValidationPass labels point at the originating source span")
{
  const auto diagnostics = validate(R"(
    project "demo" {
      package "fmt"

      executable "app" { sources [ "src/main.cpp" ] }
    }
  )");

  REQUIRE(diagnostics.size() == 1);

  //
  // `package "fmt"` is on line 3 (project line 2, blank gives nothing here,
  // the package is the next non-empty line — counts vary slightly with the
  // R-string indent, so we just assert it is in the first few lines).
  //

  REQUIRE(diagnostics[0].labels[0].span.begin.line >= 2);
  REQUIRE(diagnostics[0].labels[0].span.begin.line <= 5);
}

TEST_CASE("FrontendPipeline::backend with --name ninja runs NinjaValidationPass")
{
  //
  // integration: the pipeline routes the backend name into validation pass
  // selection. With "ninja" the unsupported-feature warnings show up on
  // result.semantic_diagnostics; with "cmake" they do not.
  //
  // We use an interface target so FilesystemValidationPass does not abort
  // the pipeline with G003 (no source files declared, so nothing to check).
  //

  const std::string source = R"(
    project "demo" {
      package "fmt"

      interface "iface" {}
    }
  )";

  auto ninja_result = Melon::FrontendPipeline::backend_source("p.melon", source, "ninja");

  bool found_b003 = false;

  for (const auto& diagnostic : ninja_result.semantic_diagnostics)
  {
    if (diagnostic.code == Melon::DiagnosticCode::UnsupportedBackendFeature)
    {
      found_b003 = true;

      break;
    }
  }

  REQUIRE(found_b003);

  //
  // the cmake-backed run keeps B003 quiet — cmake supports every construct
  // in this source.
  //

  auto cmake_result = Melon::FrontendPipeline::backend_source("p.melon", source, "cmake");

  for (const auto& diagnostic : cmake_result.semantic_diagnostics)
  {
    REQUIRE(diagnostic.code != Melon::DiagnosticCode::UnsupportedBackendFeature);
  }
}
