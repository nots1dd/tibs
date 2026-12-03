#include <catch2/catch_test_macros.hpp>

#include <Melon/AST/ASTContext.hpp>
#include <Melon/AST/DependencyNode.hpp>
#include <Melon/AST/ProjectNode.hpp>
#include <Melon/Diagnostics/ErrorCodes.hpp>
#include <Melon/Lexer/Lexer.hpp>
#include <Melon/Parser/Parser.hpp>

namespace
{

struct Fixture
{
  Melon::ASTContext context;

  auto run(const std::string& source) -> Melon::TranslationUnit
  {
    Melon::Lexer lexer(source);

    auto tokens = lexer.tokenize();

    REQUIRE(lexer.diagnostics().empty());

    parser.emplace(context, std::move(tokens));

    return parser->parse();
  }

  std::optional<Melon::Parser> parser;
};

} // namespace

TEST_CASE("bare dependency parses without a body")
{
  Fixture fixture;

  auto unit = fixture.run(R"(
    project "app" {
      dependency "fmt"
    }
  )");

  REQUIRE(fixture.parser->diagnostics().empty());

  auto* project = dynamic_cast<Melon::ProjectNode*>(unit.statements[0]);
  REQUIRE(project != nullptr);
  REQUIRE(project->statements.size() == 1);

  auto* dependency = dynamic_cast<Melon::DependencyNode*>(project->statements[0]);
  REQUIRE(dependency != nullptr);
  REQUIRE(dependency->package == "fmt");
  REQUIRE(dependency->symbol_name.view() == "fmt");
  REQUIRE(dependency->required);
  REQUIRE(!dependency->fetch.has_value());
}

TEST_CASE("dependency body parses version, components, links, required")
{
  Fixture fixture;

  auto unit = fixture.run(R"(
    project "app" {
      dependency "Boost" {
        version    ">=1.80"
        components ["filesystem", "system"]
        links      ["Boost::filesystem", "Boost::system"]
        required   false
      }
    }
  )");

  REQUIRE(fixture.parser->diagnostics().empty());

  auto* project = dynamic_cast<Melon::ProjectNode*>(unit.statements[0]);
  REQUIRE(project != nullptr);

  auto* dependency = dynamic_cast<Melon::DependencyNode*>(project->statements[0]);
  REQUIRE(dependency != nullptr);
  REQUIRE(dependency->package == "Boost");
  REQUIRE(dependency->symbol_name.view() == "boost");
  REQUIRE(dependency->version_constraint == ">=1.80");
  REQUIRE(dependency->components.size() == 2);
  REQUIRE(dependency->links.size() == 2);
  REQUIRE(!dependency->required);
}

TEST_CASE("dependency fetch body parses git and tag")
{
  Fixture fixture;

  auto unit = fixture.run(R"(
    project "app" {
      dependency "catch2" {
        fetch {
          git "https://github.com/catchorg/Catch2.git"
          tag "v3.8.1"
        }
      }
    }
  )");

  REQUIRE(fixture.parser->diagnostics().empty());

  auto* project = dynamic_cast<Melon::ProjectNode*>(unit.statements[0]);
  REQUIRE(project != nullptr);

  auto* dependency = dynamic_cast<Melon::DependencyNode*>(project->statements[0]);
  REQUIRE(dependency != nullptr);
  REQUIRE(dependency->fetch.has_value());
  REQUIRE(dependency->fetch->git == "https://github.com/catchorg/Catch2.git");
  REQUIRE(dependency->fetch->tag == "v3.8.1");
}

TEST_CASE("dependency without a name errors")
{
  Fixture fixture;

  fixture.run(R"(
    project "app" {
      dependency { version ">=1" }
    }
  )");

  const auto& diags = fixture.parser->diagnostics();

  REQUIRE(!diags.empty());
  REQUIRE(diags[0].code == Melon::DiagnosticCode::ExpectedDependencyName);
}

TEST_CASE("unknown dependency body key errors")
{
  Fixture fixture;

  fixture.run(R"(
    project "app" {
      dependency "fmt" {
        upstream "git@example.com"
      }
    }
  )");

  const auto& diags = fixture.parser->diagnostics();

  REQUIRE(!diags.empty());
  REQUIRE(diags[0].code == Melon::DiagnosticCode::UnknownBlockKey);
}

TEST_CASE("unknown fetch key errors")
{
  Fixture fixture;

  fixture.run(R"(
    project "app" {
      dependency "fmt" {
        fetch {
          branch "main"
        }
      }
    }
  )");

  const auto& diags = fixture.parser->diagnostics();

  REQUIRE(!diags.empty());
  REQUIRE(diags[0].code == Melon::DiagnosticCode::UnknownBlockKey);
}
