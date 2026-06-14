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
  auto result = Melon::FrontendPipeline::graph_source("conditional.melon", source);

  REQUIRE(result.success);
  REQUIRE(result.semantic_diagnostics.empty());

  Melon::BackendContext      backend_context;
  Melon::BackendLoweringPass lowering{backend_context};

  auto backend_graph = lowering.run(result.build_graph);

  std::stringstream  stream;
  Melon::CMakeBackend backend;

  backend.emit(stream, backend_graph);

  return stream.str();
}

} // namespace

TEST_CASE("cmake backend emits AND/OR/NOT for logical operators")
{
  const std::string source = R"(
    project "app" {
      option a = true "A"
      option b = false "B"
      option c = true "C"

      if a && b || c {
        message "matched"
      }
    }
  )";

  const auto output = render(source);

  REQUIRE(output.find("if(a AND b OR c)") != std::string::npos);
}

TEST_CASE("cmake backend emits STREQUAL for ==")
{
  const std::string source = R"(
    project "app" {
      let target_os = "Linux"

      if target_os == "Linux" {
        message "linux"
      }
    }
  )";

  const auto output = render(source);

  REQUIRE(output.find("if(target_os STREQUAL Linux)") != std::string::npos);
}

TEST_CASE("cmake backend emits NOT (a STREQUAL b) for !=")
{
  const std::string source = R"(
    project "app" {
      let target_os = "Linux"

      if target_os != "Windows" {
        message "not windows"
      }
    }
  )";

  const auto output = render(source);

  REQUIRE(output.find("if(NOT (target_os STREQUAL Windows))") != std::string::npos);
}

TEST_CASE("cmake backend emits relational operators")
{
  const std::string source = R"(
    project "app" {
      let threads = 8

      if threads >= 4 and threads < 16 {
        message "ok"
      }
    }
  )";

  const auto output = render(source);

  REQUIRE(output.find("if(threads GREATER_EQUAL 4 AND threads LESS 16)") != std::string::npos);
}

TEST_CASE("cmake backend emits NOT for unary !")
{
  const std::string source = R"(
    project "app" {
      option enabled = true "E"

      if !enabled {
        message "off"
      }
    }
  )";

  const auto output = render(source);

  REQUIRE(output.find("if(NOT enabled)") != std::string::npos);
}

TEST_CASE("cmake backend parenthesises lower-precedence sub-expressions")
{
  const std::string source = R"(
    project "app" {
      option a = true "A"
      option b = false "B"
      option c = true "C"

      if (a or b) and c {
        message "matched"
      }
    }
  )";

  const auto output = render(source);

  //
  // a or b is OR (precedence 0); enclosing AND has higher precedence (1), so
  // the OR must be parenthesised in the emitted CMake to preserve grouping.
  //

  REQUIRE(output.find("if((a OR b) AND c)") != std::string::npos);
}

TEST_CASE("cmake backend keeps unary NOT tight around its operand")
{
  const std::string source = R"(
    project "app" {
      option enabled = true "E"
      option ready = false "R"

      if not enabled and ready {
        message "matched"
      }
    }
  )";

  const auto output = render(source);

  //
  // NOT binds tighter than AND so no parens around `NOT enabled` are needed;
  // the CMake parser groups it the same way Melon did.
  //

  REQUIRE(output.find("if(NOT enabled AND ready)") != std::string::npos);
}
