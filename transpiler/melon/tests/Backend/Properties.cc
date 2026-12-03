#include <catch2/catch_test_macros.hpp>

#include <sstream>

#include <Melon/Backend/BackendContext.hpp>
#include <Melon/Backend/BackendLoweringPass.hpp>
#include <Melon/Backend/Backends/CMakeBackend.hpp>
#include <Melon/CLI/FrontendPipeline.hpp>

namespace
{

auto render(const std::string& source) -> std::string
{
  auto result = Melon::FrontendPipeline::graph_source("props.melon", source);

  //
  // on-disk sources do not exist in these tests, so filesystem validation
  // may emit G003/G005; every other error is a real failure.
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

  Melon::BackendContext      backend_context;
  Melon::BackendLoweringPass lowering{backend_context};

  auto backend_graph = lowering.run(result.build_graph);

  std::stringstream   stream;
  Melon::CMakeBackend backend;

  backend.emit(stream, backend_graph);

  return stream.str();
}

} // namespace

TEST_CASE("compile_options emits target_compile_options with visibility")
{
  const std::string source = R"(
    project "app" {
      static_library "core" {
        compile_options public  [ "-Wall" ]
        compile_options private [ "-O3" ]
      }
    }
  )";

  const auto output = render(source);

  REQUIRE(output.find("target_compile_options(core") != std::string::npos);
  REQUIRE(output.find("PUBLIC\n        -Wall") != std::string::npos);
  REQUIRE(output.find("PRIVATE\n        -O3") != std::string::npos);
}

TEST_CASE("deps string entries emit target_link_libraries with raw names and visibility")
{
  const std::string source = R"(
    project "app" {
      executable "app" {
        sources ["main.cpp"]
        deps public  [ "fmt::fmt" ]
        deps private [ "pthread", "m" ]
      }
    }
  )";

  const auto output = render(source);

  REQUIRE(output.find("target_link_libraries(app") != std::string::npos);
  REQUIRE(output.find("PUBLIC\n        fmt::fmt") != std::string::npos);
  REQUIRE(output.find("PRIVATE\n        pthread\n        m") != std::string::npos);
}

TEST_CASE("deps with a target and a system library emit two target_link_libraries calls")
{
  const std::string source = R"(
    project "app" {
      static_library "core" {
        sources ["core.cpp"]
      }

      executable "app" {
        sources ["main.cpp"]
        deps [ core, "pthread" ]
      }
    }
  )";

  const auto output = render(source);

  //
  // both go through target_link_libraries: the target dep and the raw system
  // library stay in separate calls so the generated file mirrors the source
  // distinction.
  //

  REQUIRE(output.find("PRIVATE\n        core") != std::string::npos);
  REQUIRE(output.find("PRIVATE\n        pthread") != std::string::npos);
}

TEST_CASE("link_options emit target_link_options")
{
  const std::string source = R"(
    project "app" {
      interface "sanitizers" {
        link_options interface [ "-fsanitize=address" ]
      }
    }
  )";

  const auto output = render(source);

  REQUIRE(output.find("target_link_options(sanitizers") != std::string::npos);
  REQUIRE(output.find("INTERFACE\n        -fsanitize=address") != std::string::npos);
}

TEST_CASE("project-scope standards become per-target defaults, not globals")
{
  const std::string source = R"(
    project "app" {
      cpp_std 23

      static_library "core" {
        sources ["core.cpp"]
      }
    }
  )";

  const auto output = render(source);

  //
  // v2: no global set(CMAKE_CXX_STANDARD ...) — the default lands on each
  // target that does not override it.
  //

  REQUIRE(output.find("set(CMAKE_CXX_STANDARD") == std::string::npos);
  REQUIRE(output.find("set_target_properties(core PROPERTIES") != std::string::npos);
  REQUIRE(output.find("CXX_STANDARD 23") != std::string::npos);
}

TEST_CASE("target-scope cpp_std overrides the project default")
{
  const std::string source = R"(
    project "app" {
      cpp_std 23

      static_library "core" {
        sources ["core.cpp"]
        cpp_std 20
      }
    }
  )";

  const auto output = render(source);

  REQUIRE(output.find("CXX_STANDARD 20") != std::string::npos);
  REQUIRE(output.find("CXX_STANDARD 23") == std::string::npos);
}

TEST_CASE("pic emits POSITION_INDEPENDENT_CODE")
{
  const std::string source = R"(
    project "app" {
      static_library "core" {
        sources ["core.cpp"]
        pic true
      }
    }
  )";

  const auto output = render(source);

  REQUIRE(output.find("POSITION_INDEPENDENT_CODE ON") != std::string::npos);
}

TEST_CASE("output_name emits OUTPUT_NAME")
{
  const std::string source = R"(
    project "app" {
      executable "app" {
        sources ["main.cpp"]
        output_name "my_app"
      }
    }
  )";

  const auto output = render(source);

  REQUIRE(output.find("OUTPUT_NAME \"my_app\"") != std::string::npos);
}

TEST_CASE("aliases emit add_library(... ALIAS ...) per name")
{
  const std::string source = R"(
    project "app" {
      static_library "core" {
        sources ["core.cpp"]
        aliases [ "Demo::core", "demo_core" ]
      }
    }
  )";

  const auto output = render(source);

  REQUIRE(output.find("add_library(Demo::core ALIAS core)") != std::string::npos);
  REQUIRE(output.find("add_library(demo_core ALIAS core)") != std::string::npos);
}

TEST_CASE("aliases are suppressed on executable targets")
{
  const std::string source = R"(
    project "app" {
      executable "app" {
        sources ["main.cpp"]
        aliases [ "Demo::app" ]
      }
    }
  )";

  const auto output = render(source);

  //
  // CMake forbids ALIAS on executables; the backend silently drops them so
  // the emitted file remains valid CMake.
  //

  REQUIRE(output.find("ALIAS") == std::string::npos);
}

TEST_CASE("defines split by visibility produce one target_compile_definitions per group")
{
  const std::string source = R"(
    project "app" {
      static_library "core" {
        sources ["core.cpp"]
        defines public  [ "EXPORTED_API" ]
        defines private [ "INTERNAL_FLAG=1" ]
      }
    }
  )";

  const auto output = render(source);

  REQUIRE(output.find("PUBLIC\n        EXPORTED_API") != std::string::npos);
  REQUIRE(output.find("PRIVATE\n        INTERNAL_FLAG=1") != std::string::npos);
}

TEST_CASE("split sources across multiple declarations accumulate, not overwrite")
{
  const std::string source = R"(
    project "app" {
      static_library "core" {
        sources [ "src/a.cpp" ]
        sources [ "src/b.cpp", "src/c.cpp" ]
      }
    }
  )";

  auto result = Melon::FrontendPipeline::graph_source("acc.melon", source);

  //
  // FilesystemValidationPass will emit G003 because these paths do not
  // exist, but the BuildGraph itself was populated before validation ran —
  // and that population is what we are checking here. Skip the success flag.
  //

  REQUIRE(result.build_graph.targets.size() == 1);

  const auto& sources = result.build_graph.targets.front()->sources;

  REQUIRE(sources.size() == 3);
}

TEST_CASE("dependency emits find_package with REQUIRED by default")
{
  const std::string source = R"(
    project "app" {
      dependency "fmt"
      dependency "Boost" { required false }
    }
  )";

  const auto output = render(source);

  REQUIRE(output.find("find_package(fmt REQUIRED)") != std::string::npos);
  REQUIRE(output.find("find_package(Boost)") != std::string::npos);
  REQUIRE(output.find("find_package(Boost REQUIRED)") == std::string::npos);
}

TEST_CASE("dependency with version and components forwards them to find_package")
{
  const std::string source = R"(
    project "app" {
      dependency "Boost" {
        version    ">=1.80"
        components ["filesystem", "system"]
      }
    }
  )";

  const auto output = render(source);

  REQUIRE(output.find("find_package(Boost 1.80 REQUIRED COMPONENTS filesystem system)") !=
          std::string::npos);
}

TEST_CASE("dependency links land on the consumer's link line")
{
  const std::string source = R"(
    project "app" {
      dependency "catch2" {
        links ["Catch2::Catch2WithMain"]
      }

      executable "tests" {
        sources ["test.cpp"]
        deps [catch2]
      }
    }
  )";

  const auto output = render(source);

  REQUIRE(output.find("target_link_libraries(tests") != std::string::npos);
  REQUIRE(output.find("Catch2::Catch2WithMain") != std::string::npos);
}

TEST_CASE("conditional target properties flatten at transpile time")
{
  //
  // v2: the configure step evaluates the condition, so the emitted file
  // carries the properties directly — no if()/endif() survives.
  //

  const std::string source = R"(
    project "app" {
      option warnings : bool = true "W"

      interface "core_iface" {
        if warnings {
          compile_options interface [ "-Wall" ]
          deps interface [ "m" ]
        }
      }
    }
  )";

  const auto output = render(source);

  REQUIRE(output.find("if(") == std::string::npos);
  REQUIRE(output.find("target_compile_options(core_iface") != std::string::npos);
  REQUIRE(output.find("-Wall") != std::string::npos);
  REQUIRE(output.find("target_link_libraries(core_iface") != std::string::npos);
  REQUIRE(output.find("INTERFACE\n        m") != std::string::npos);
}

TEST_CASE("conditional target properties drop with the untaken branch")
{
  const std::string source = R"(
    project "app" {
      option warnings : bool = false "W"

      static_library "core" {
        sources ["core.cpp"]
        if warnings {
          compile_options private [ "-Wall" ]
        }
      }
    }
  )";

  const auto output = render(source);

  REQUIRE(output.find("-Wall") == std::string::npos);
  REQUIRE(output.find("target_compile_options(core") == std::string::npos);
}
