#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>

#include <Melon/CLI/FrontendPipeline.hpp>

//
// integration tests for the glob expansion pass. These exercise the full
// pipeline path: parse → sema → graph lowering → normalization → glob
// expansion → filesystem validation. By the time `result.build_graph` is
// returned, every entry in `target->sources` is an absolute on-disk path.
//
// Each test sets up its own fixture under the system temp directory so we
// do not depend on the current working directory (ctest runs each test from
// the build dir, where the patterns we care about would not resolve).
//

namespace
{

namespace fs = std::filesystem;

class GlobIntegrationFixture
{
public:
  GlobIntegrationFixture()
  {
    root = fs::temp_directory_path() / "melon-glob-integration";

    fs::remove_all(root);

    fs::create_directories(root / "src" / "lex");
    fs::create_directories(root / "src" / "lex" / "deep");
    fs::create_directories(root / "src" / "sema");

    write(root / "src" / "main.cc", "// main");
    write(root / "src" / "extra.cpp", "// not matched by *.cc");
    write(root / "src" / "lex" / "lexer.cc", "// lexer");
    write(root / "src" / "lex" / "tokens.cc", "// tokens");
    write(root / "src" / "lex" / "deep" / "buried.cc", "// buried");
    write(root / "src" / "sema" / "sema.cc", "// sema");

    previous_cwd = fs::current_path();

    fs::current_path(root);
  }

  ~GlobIntegrationFixture()
  {
    fs::current_path(previous_cwd);

    fs::remove_all(root);
  }

  GlobIntegrationFixture(const GlobIntegrationFixture&)                    = delete;
  GlobIntegrationFixture(GlobIntegrationFixture&&)                         = delete;
  auto operator=(const GlobIntegrationFixture&) -> GlobIntegrationFixture& = delete;
  auto operator=(GlobIntegrationFixture&&) -> GlobIntegrationFixture&      = delete;

  fs::path root;
  fs::path previous_cwd;

private:
  static auto write(const fs::path& p, const std::string& content) -> void
  {
    std::ofstream out{p};

    out << content;
  }
};

} // namespace

TEST_CASE_METHOD(GlobIntegrationFixture,
                 "source patterns expand to concrete on-disk files")
{
  const std::string source = R"(
    project "demo" {
      static_library "core" {
        sources [ "src/lex/*.cc" ]
      }
    }
  )";

  auto result = Melon::FrontendPipeline::graph_source("p.melon", source);

  REQUIRE(result.success);
  REQUIRE(result.build_graph.targets.size() == 1);

  const auto& sources = result.build_graph.targets.front()->sources;

  //
  // src/lex/ has lexer.cc and tokens.cc directly. deep/buried.cc must NOT
  // be picked up by single-segment `*.cc`.
  //

  REQUIRE(sources.size() == 2);

  for (const auto& src : sources)
  {
    REQUIRE(src.path.is_absolute());

    const auto s = src.path.generic_string();

    REQUIRE(s.find('*') == std::string::npos);
    REQUIRE(s.find('?') == std::string::npos);
  }
}

TEST_CASE_METHOD(GlobIntegrationFixture,
                 "recursive ** matches files in nested directories")
{
  const std::string source = R"(
    project "demo" {
      static_library "core" {
        sources [ "src/**/*.cc" ]
      }
    }
  )";

  auto result = Melon::FrontendPipeline::graph_source("p.melon", source);

  REQUIRE(result.success);

  const auto& sources = result.build_graph.targets.front()->sources;

  //
  // expected: main.cc, lex/lexer.cc, lex/tokens.cc, lex/deep/buried.cc,
  // sema/sema.cc — five .cc files. extra.cpp is excluded by extension.
  //

  REQUIRE(sources.size() == 5);

  bool found_main   = false;
  bool found_buried = false;

  for (const auto& src : sources)
  {
    if (src.path.filename() == "main.cc")
    {
      found_main = true;
    }

    if (src.path.filename() == "buried.cc")
    {
      found_buried = true;
    }
  }

  REQUIRE(found_main);
  REQUIRE(found_buried);
}

TEST_CASE_METHOD(GlobIntegrationFixture,
                 "a pattern that matches nothing emits G006 NoGlobMatch")
{
  const std::string source = R"(
    project "demo" {
      static_library "core" {
        sources [ "src/lex/*.cc", "src/nope/*.cc" ]
      }
    }
  )";

  auto result = Melon::FrontendPipeline::graph_source("p.melon", source);

  bool found = false;

  for (const auto& diagnostic : result.semantic_diagnostics)
  {
    if (diagnostic.code == Melon::DiagnosticCode::NoGlobMatch)
    {
      found = true;

      REQUIRE(diagnostic.severity == Melon::DiagnosticSeverity::Warning);
    }
  }

  REQUIRE(found);

  //
  // the failing pattern is dropped from the source list so it is not also
  // double-counted as a G003 MissingSourceFile. The other pattern's expanded
  // files still survive — partial success is the design.
  //

  const auto& sources = result.build_graph.targets.front()->sources;

  REQUIRE(sources.size() == 2);

  for (const auto& src : sources)
  {
    REQUIRE(src.path.generic_string().find("nope") == std::string::npos);
  }
}

TEST_CASE_METHOD(GlobIntegrationFixture,
                 "literal source paths bypass expansion entirely")
{
  const std::string source = R"(
    project "demo" {
      static_library "core" {
        sources [ "src/lex/lexer.cc" ]
      }
    }
  )";

  auto result = Melon::FrontendPipeline::graph_source("p.melon", source);

  REQUIRE(result.success);

  const auto& sources = result.build_graph.targets.front()->sources;

  REQUIRE(sources.size() == 1);
  REQUIRE(sources[0].path.filename() == "lexer.cc");
}

TEST_CASE_METHOD(GlobIntegrationFixture,
                 "expanded entries inherit the pattern's source span")
{
  //
  // a duplicate file (G004) emitted later should point at the pattern's
  // line, not at an empty span. This guards against a regression where the
  // expansion pass would forget to copy SourceFile::span.
  //

  const std::string source = R"(
    project "demo" {
      static_library "core" {
        sources [ "src/lex/*.cc", "src/lex/lexer.cc" ]
      }
    }
  )";

  auto result = Melon::FrontendPipeline::graph_source("p.melon", source);

  bool found_dupe = false;

  for (const auto& diagnostic : result.semantic_diagnostics)
  {
    if (diagnostic.code == Melon::DiagnosticCode::DuplicateSourceFile)
    {
      found_dupe = true;

      REQUIRE(diagnostic.labels[0].span.begin.line >= 4);
    }
  }

  REQUIRE(found_dupe);
}
