#include <catch2/catch_test_macros.hpp>

#include <Melon/CLI/FrontendPipeline.hpp>

namespace
{

auto configure(const std::string& source)
{
  return Melon::FrontendPipeline::graph_source("eval.melon", source);
}

} // namespace

TEST_CASE("array concatenation with + flattens into the property")
{
  const std::string source = R"(
    project "demo" {
      let base   = ["-Wall", "-Wextra"]
      let strict = base + ["-Wpedantic"]

      executable "app" {
        sources ["main.cpp"]
        compile_options private strict
      }
    }
  )";

  auto result = configure(source);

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

  const auto& flags = result.build_graph.targets[0]->compile_options;

  REQUIRE(flags.size() == 3);
  REQUIRE(flags[0].value == "-Wall");
  REQUIRE(flags[1].value == "-Wextra");
  REQUIRE(flags[2].value == "-Wpedantic");
}

TEST_CASE("string concatenation with +")
{
  const std::string source = R"(
    project "demo" {
      let prefix = "/usr"
      let full   = prefix + "/local"

      executable "app" {
        sources ["main.cpp"]
        defines ["PREFIX=${full}"]
      }
    }
  )";

  auto result = configure(source);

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

  REQUIRE(result.build_graph.targets[0]->defines[0].value == "PREFIX=/usr/local");
}

TEST_CASE("typed options: int and choice evaluate")
{
  const std::string source = R"(
    project "demo" {
      option jobs : int = 8 "parallelism"
      option mode : choice ["debug", "release"] = "debug" "build mode"

      if mode == "debug" {
        executable "dbg" { sources ["d.cpp"] }
      } else {
        executable "rel" { sources ["r.cpp"] }
      }

      if jobs >= 4 {
        executable "parallel" { sources ["p.cpp"] }
      }
    }
  )";

  auto result = configure(source);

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

  REQUIRE(result.build_graph.targets.size() == 2);
  REQUIRE(result.build_graph.targets[0]->name.view() == "dbg");
  REQUIRE(result.build_graph.targets[1]->name.view() == "parallel");
}

TEST_CASE("option type mismatch on the default is S012")
{
  const std::string source = R"(
    project "demo" {
      option jobs : int = "eight"
    }
  )";

  auto result = Melon::FrontendPipeline::analyze_source("option-type.melon", source);

  REQUIRE_FALSE(result.success);

  bool found = false;

  for (const auto& diagnostic : result.semantic_diagnostics)
  {
    if (diagnostic.code == Melon::DiagnosticCode::OptionTypeMismatch)
    {
      found = true;
      break;
    }
  }

  REQUIRE(found);
}

TEST_CASE("choice default outside the choice list is S013")
{
  const std::string source = R"(
    project "demo" {
      option mode : choice ["debug", "release"] = "debgu"
    }
  )";

  auto result = Melon::FrontendPipeline::analyze_source("choice-default.melon", source);

  REQUIRE_FALSE(result.success);

  bool found = false;

  for (const auto& diagnostic : result.semantic_diagnostics)
  {
    if (diagnostic.code == Melon::DiagnosticCode::InvalidChoiceDefault)
    {
      found = true;
      break;
    }
  }

  REQUIRE(found);
}

TEST_CASE("comparison between incompatible types is S015")
{
  const std::string source = R"(
    project "demo" {
      option jobs : int = 8

      if jobs == "eight" {
        executable "app" { sources ["a.cpp"] }
      }
    }
  )";

  auto result = configure(source);

  REQUIRE_FALSE(result.success);

  bool found = false;

  for (const auto& diagnostic : result.semantic_diagnostics)
  {
    if (diagnostic.code == Melon::DiagnosticCode::ComparisonTypeMismatch)
    {
      found = true;
      break;
    }
  }

  REQUIRE(found);
}

TEST_CASE("version attributes compare component-wise")
{
  const std::string source = R"(
    project "demo" {
      let have = "1.10.0"

      if have >= "1.9" {
        executable "new" { sources ["n.cpp"] }
      } else {
        executable "old" { sources ["o.cpp"] }
      }
    }
  )";

  auto result = configure(source);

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
  REQUIRE(result.build_graph.targets[0]->name.view() == "new");
}

TEST_CASE("redefining a variable is a duplicate-symbol error")
{
  const std::string source = R"(
    project "demo" {
      let x = ["a"]
      let x = ["b"]
    }
  )";

  auto result = configure(source);

  REQUIRE_FALSE(result.success);

  bool found = false;

  for (const auto& diagnostic : result.semantic_diagnostics)
  {
    if (diagnostic.code == Melon::DiagnosticCode::DuplicateSymbolInScope)
    {
      found = true;
      break;
    }
  }

  REQUIRE(found);
}

TEST_CASE("using a variable before its declaration is C004")
{
  const std::string source = R"(
    project "demo" {
      if later {
        executable "app" { sources ["a.cpp"] }
      }

      let later = true
    }
  )";

  auto result = configure(source);

  REQUIRE_FALSE(result.success);

  bool found = false;

  for (const auto& diagnostic : result.semantic_diagnostics)
  {
    if (diagnostic.code == Melon::DiagnosticCode::ValueNotYetDeclared)
    {
      found = true;
      break;
    }
  }

  REQUIRE(found);
}

TEST_CASE("unknown attribute is S016")
{
  const std::string source = R"(
    project "demo" {
      if host.kernel == "linux" {
        executable "app" { sources ["a.cpp"] }
      }
    }
  )";

  auto result = Melon::FrontendPipeline::analyze_source("attr.melon", source);

  REQUIRE_FALSE(result.success);

  bool found = false;

  for (const auto& diagnostic : result.semantic_diagnostics)
  {
    if (diagnostic.code == Melon::DiagnosticCode::UnknownAttribute)
    {
      found = true;
      break;
    }
  }

  REQUIRE(found);
}

TEST_CASE("unknown check kind is S017")
{
  const std::string source = R"(
    project "demo" {
      if check has_everything "x" {
        executable "app" { sources ["a.cpp"] }
      }
    }
  )";

  auto result = Melon::FrontendPipeline::analyze_source("check-kind.melon", source);

  REQUIRE_FALSE(result.success);

  bool found = false;

  for (const auto& diagnostic : result.semantic_diagnostics)
  {
    if (diagnostic.code == Melon::DiagnosticCode::UnknownCheckKind)
    {
      found = true;
      break;
    }
  }

  REQUIRE(found);
}
