#include <catch2/catch_test_macros.hpp>

#include <sstream>

#include <Melon/Backend/BackendContext.hpp>
#include <Melon/Backend/BackendLoweringPass.hpp>
#include <Melon/Backend/Backends/CMakeBackend.hpp>
#include <Melon/CLI/FrontendPipeline.hpp>

namespace
{

//
// v2 resolve mode: conditionals evaluate at transpile time, so the emitted
// CMake contains only the taken branch. These tests assert *which* target
// survives, which is the observable of the evaluation.
//

auto render(const std::string& source) -> std::string
{
  auto result = Melon::FrontendPipeline::graph_source("conditional.melon", source);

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

TEST_CASE("logical operators evaluate at transpile time: AND/OR/NOT")
{
  const std::string source = R"(
    project "app" {
      option a : bool = true  "A"
      option b : bool = false "B"
      option c : bool = true  "C"

      if a && b || c {
        executable "taken" { sources ["t.cpp"] }
      } else {
        executable "skipped" { sources ["s.cpp"] }
      }
    }
  )";

  const auto output = render(source);

  REQUIRE(output.find("add_executable(taken") != std::string::npos);
  REQUIRE(output.find("add_executable(skipped") == std::string::npos);
  REQUIRE(output.find("if(") == std::string::npos);
}

TEST_CASE("string equality == picks the matching branch")
{
  const std::string source = R"(
    project "app" {
      let target_os = "Linux"

      if target_os == "Linux" {
        executable "linux" { sources ["l.cpp"] }
      } else {
        executable "other" { sources ["o.cpp"] }
      }
    }
  )";

  const auto output = render(source);

  REQUIRE(output.find("add_executable(linux") != std::string::npos);
  REQUIRE(output.find("add_executable(other") == std::string::npos);
}

TEST_CASE("string inequality != picks the else branch on match")
{
  const std::string source = R"(
    project "app" {
      let target_os = "Linux"

      if target_os != "Linux" {
        executable "taken" { sources ["t.cpp"] }
      } else {
        executable "skipped" { sources ["s.cpp"] }
      }
    }
  )";

  const auto output = render(source);

  REQUIRE(output.find("add_executable(taken") == std::string::npos);
  REQUIRE(output.find("add_executable(skipped") != std::string::npos);
}

TEST_CASE("numeric relational operators compare numerically")
{
  const std::string source = R"(
    project "app" {
      let threads = 8

      if threads >= 4 and threads < 16 {
        executable "ranged" { sources ["r.cpp"] }
      }
    }
  )";

  const auto output = render(source);

  REQUIRE(output.find("add_executable(ranged") != std::string::npos);
}

TEST_CASE("unary ! negates options")
{
  const std::string source = R"(
    project "app" {
      option enabled : bool = false "E"

      if !enabled {
        executable "off" { sources ["off.cpp"] }
      }
    }
  )";

  const auto output = render(source);

  REQUIRE(output.find("add_executable(off") != std::string::npos);
}

TEST_CASE("parenthesised groups drive evaluation order")
{
  const std::string source = R"(
    project "app" {
      option a : bool = true  "A"
      option b : bool = false "B"
      option c : bool = false "C"

      if (a or b) and c {
        executable "taken" { sources ["t.cpp"] }
      } else {
        executable "skipped" { sources ["s.cpp"] }
      }
    }
  )";

  const auto output = render(source);

  //
  // (a or b) and c == (true) and false == false -> else branch
  //

  REQUIRE(output.find("add_executable(taken") == std::string::npos);
  REQUIRE(output.find("add_executable(skipped") != std::string::npos);
}

TEST_CASE("unary not binds tighter than and")
{
  const std::string source = R"(
    project "app" {
      option enabled : bool = true  "E"
      option ready   : bool = false "R"

      if not enabled and ready {
        executable "taken" { sources ["t.cpp"] }
      } else {
        executable "skipped" { sources ["s.cpp"] }
      }
    }
  )";

  const auto output = render(source);

  //
  // (not true) and false == false -> else branch
  //

  REQUIRE(output.find("add_executable(taken") == std::string::npos);
  REQUIRE(output.find("add_executable(skipped") != std::string::npos);
}

TEST_CASE("host facts resolve in conditions")
{
  const std::string source = R"(
    project "app" {
      if host.os == "linux" {
        executable "linux_only" { sources ["l.cpp"] }
      }
      if host.os == "windows" {
        executable "windows_only" { sources ["w.cpp"] }
      }
    }
  )";

  const auto output = render(source);

#if defined(__linux__)
  REQUIRE(output.find("add_executable(linux_only") != std::string::npos);
  REQUIRE(output.find("add_executable(windows_only") == std::string::npos);
#else
  REQUIRE(output.find("add_executable(linux_only") == std::string::npos);
#endif
}
