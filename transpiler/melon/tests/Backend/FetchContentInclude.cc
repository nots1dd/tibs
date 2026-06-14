#include <catch2/catch_test_macros.hpp>

#include <Melon/Backend/BackendContext.hpp>
#include <Melon/Backend/BackendLoweringPass.hpp>
#include <Melon/Backend/Backends/CMakeBackend.hpp>
#include <Melon/CLI/FrontendPipeline.hpp>
#include <sstream>

namespace
{

auto compile_to_cmake(const std::string& filename, const std::string& source) -> std::string
{
  auto result = Melon::FrontendPipeline::graph_source(filename, source);

  REQUIRE(result.success);
  REQUIRE(result.semantic_diagnostics.empty());

  Melon::BackendContext      backend_context;
  Melon::BackendLoweringPass lowering{backend_context};

  auto backend_graph = lowering.run(result.build_graph);

  std::stringstream   stream;
  Melon::CMakeBackend backend;
  backend.emit(stream, backend_graph);

  return stream.str();
}

} // namespace

TEST_CASE("cmake backend emits include() for include statements")
{
  const std::string source = R"(
    project "app" {
      include "cmake/Sanitizers.cmake"
    }
  )";

  const auto output = compile_to_cmake("include.melon", source);

  REQUIRE(output.find("include(\"cmake/Sanitizers.cmake\")") != std::string::npos);
}

TEST_CASE("cmake backend emits FetchContent_Declare + MakeAvailable")
{
  const std::string source = R"(
    project "app" {
      fetch_content fmt {
        url "https://github.com/fmtlib/fmt.git"
        tag "10.2.1"
      }
    }
  )";

  const auto output = compile_to_cmake("fetch.melon", source);

  REQUIRE(output.find("include(FetchContent)") != std::string::npos);
  REQUIRE(output.find("FetchContent_Declare(fmt") != std::string::npos);
  REQUIRE(output.find("GIT_REPOSITORY \"https://github.com/fmtlib/fmt.git\"") != std::string::npos);
  REQUIRE(output.find("GIT_TAG \"10.2.1\"") != std::string::npos);
  REQUIRE(output.find("FetchContent_MakeAvailable(fmt)") != std::string::npos);
}

TEST_CASE("cmake backend maps fetch_content branch/commit to GIT_TAG and hash to URL_HASH")
{
  const std::string source = R"(
    project "app" {
      fetch_content alpha {
        url "https://example.com/alpha.git"
        branch "main"
      }
      fetch_content beta {
        url "https://example.com/beta.tar.gz"
        hash "SHA256=deadbeef"
      }
    }
  )";

  const auto output = compile_to_cmake("fetch-alts.melon", source);

  REQUIRE(output.find("FetchContent_Declare(alpha") != std::string::npos);
  REQUIRE(output.find("GIT_TAG \"main\"") != std::string::npos);

  REQUIRE(output.find("FetchContent_Declare(beta") != std::string::npos);
  REQUIRE(output.find("URL_HASH \"SHA256=deadbeef\"") != std::string::npos);
}

TEST_CASE("cmake backend forwards unknown fetch_content keys with uppercased name")
{
  const std::string source = R"(
    project "app" {
      fetch_content custom {
        url "https://example.com/custom.git"
        source_subdir "subdir"
      }
    }
  )";

  const auto output = compile_to_cmake("fetch-unknown.melon", source);

  REQUIRE(output.find("SOURCE_SUBDIR \"subdir\"") != std::string::npos);
}

TEST_CASE("cmake backend emits target-scoped include and fetch_content")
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

  const auto output = compile_to_cmake("target-scope.melon", source);

  REQUIRE(output.find("include(\"target/extra.cmake\")") != std::string::npos);
  REQUIRE(output.find("FetchContent_Declare(json") != std::string::npos);
  REQUIRE(output.find("GIT_REPOSITORY \"https://github.com/nlohmann/json.git\"") !=
          std::string::npos);
  REQUIRE(output.find("GIT_TAG \"v3.11.3\"") != std::string::npos);
  REQUIRE(output.find("FetchContent_MakeAvailable(json)") != std::string::npos);
}
