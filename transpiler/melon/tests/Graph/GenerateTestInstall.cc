#include <catch2/catch_test_macros.hpp>

#include <Melon/CLI/FrontendPipeline.hpp>

TEST_CASE("generate lowers to a graph rule with interpolated command")
{
  const std::string source = R"(
    project "demo" {
      generate parser {
        inputs  ["src/grammar.y"]
        outputs ["parser.tab.cc", "parser.tab.hh"]
        command "bison -d ${inputs} -o ${outputs[0]} --defines=${outputs[1]}"
      }

      executable "app" {
        sources ["src/main.cpp"] + parser.outputs
      }
    }
  )";

  auto result = Melon::FrontendPipeline::graph_source("generate.melon", source);

  //
  // the sources do not exist on disk, so filesystem validation emits G003;
  // the graph is populated before validation runs, which is what we check.
  //

  REQUIRE(result.build_graph.generates.size() == 1);

  const auto* rule = result.build_graph.generates[0];

  REQUIRE(rule->name == "parser");
  REQUIRE(rule->command == "bison -d src/grammar.y -o parser.tab.cc --defines=parser.tab.hh");

  //
  // the consumer's sources carry the generated flag and the edge is wired
  //

  const auto* target = result.build_graph.targets[0];

  REQUIRE(target->sources.size() == 3);
  REQUIRE_FALSE(target->sources[0].generated);
  REQUIRE(target->sources[1].generated);
  REQUIRE(target->sources[1].path == "parser.tab.cc");
  REQUIRE(target->sources[2].generated);
  REQUIRE(target->generate_edges.size() == 1);
}

TEST_CASE("test lowers to a graph test case wired to its target")
{
  const std::string source = R"(
    project "demo" {
      executable "app" {
        sources ["main.cpp"]
      }

      test "app_smoke" {
        run app
        args ["--verbose", "--fast"]
        timeout 30
      }
    }
  )";

  auto result = Melon::FrontendPipeline::graph_source("test.melon", source);

  REQUIRE(result.build_graph.tests.size() == 1);

  const auto& test = result.build_graph.tests[0];

  REQUIRE(test.name == "app_smoke");
  REQUIRE(test.run == result.build_graph.targets[0]);
  REQUIRE(test.args.size() == 2);
  REQUIRE(test.timeout == 30);
}

TEST_CASE("install statements lower to install rules")
{
  const std::string source = R"(
    project "demo" {
      executable "app" {
        sources ["main.cpp"]
        install true
      }

      install_headers ["include/demo"]
      install_data ["docs/demo.1"] dir "share/man/man1"
    }
  )";

  auto result = Melon::FrontendPipeline::graph_source("install.melon", source);

  //
  // install file existence is validated (the files do not exist here), so we
  // tolerate G003 and inspect the graph directly.
  //

  REQUIRE(result.build_graph.installs.size() == 2);
  REQUIRE(result.build_graph.installs[0].kind == Melon::InstallKind::Headers);
  REQUIRE(result.build_graph.installs[1].kind == Melon::InstallKind::Data);
  REQUIRE(result.build_graph.installs[1].dir == "share/man/man1");

  REQUIRE(result.build_graph.targets[0]->install);
}

TEST_CASE("interface targets reject sources with S018")
{
  const std::string source = R"(
    project "demo" {
      interface "bad" {
        sources ["x.cpp"]
      }
    }
  )";

  auto result = Melon::FrontendPipeline::analyze_source("iface-sources.melon", source);

  REQUIRE_FALSE(result.success);

  bool found = false;

  for (const auto& diagnostic : result.semantic_diagnostics)
  {
    if (diagnostic.code == Melon::DiagnosticCode::InterfaceTargetSources)
    {
      found = true;
      break;
    }
  }

  REQUIRE(found);
}
