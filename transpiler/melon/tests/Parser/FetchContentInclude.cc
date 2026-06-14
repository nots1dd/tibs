#include <catch2/catch_test_macros.hpp>

#include <Melon/AST/ASTContext.hpp>
#include <Melon/AST/BuildDirectiveNodes.hpp>
#include <Melon/AST/LiteralNode.hpp>
#include <Melon/AST/ProjectNode.hpp>
#include <Melon/Diagnostics/ErrorCodes.hpp>
#include <Melon/Lexer/Lexer.hpp>
#include <Melon/Parser/Parser.hpp>

TEST_CASE("include statement parses with a string path")
{
  const std::string source = R"(
    project "app" {
      include "cmake/Sanitizers.cmake"
    }
  )";

  Melon::Lexer lexer(source);
  auto         tokens = lexer.tokenize();

  REQUIRE(lexer.diagnostics().empty());

  Melon::ASTContext context;
  Melon::Parser     parser(context, std::move(tokens));

  auto unit = parser.parse();

  REQUIRE(parser.diagnostics().empty());

  auto* project = dynamic_cast<Melon::ProjectNode*>(unit.statements[0]);
  REQUIRE(project != nullptr);
  REQUIRE(project->statements.size() == 1);

  auto* include = dynamic_cast<Melon::IncludeNode*>(project->statements[0]);
  REQUIRE(include != nullptr);

  auto* path = dynamic_cast<Melon::LiteralNode*>(include->path);
  REQUIRE(path != nullptr);
  REQUIRE(path->type == Melon::LiteralType::String);
  REQUIRE(std::get<std::string>(path->value) == "cmake/Sanitizers.cmake");
}

TEST_CASE("include with no path emits ExpectedIncludePath")
{
  const std::string source = R"(
    project "app" {
      include
    }
  )";

  Melon::Lexer lexer(source);
  auto         tokens = lexer.tokenize();

  REQUIRE(lexer.diagnostics().empty());

  Melon::ASTContext context;
  Melon::Parser     parser(context, std::move(tokens));

  (void)parser.parse();

  const auto& diags = parser.diagnostics();
  REQUIRE(!diags.empty());

  bool found = false;
  for (const auto& diag : diags)
  {
    if (diag.code == Melon::DiagnosticCode::ExpectedIncludePath)
    {
      found = true;
      break;
    }
  }
  REQUIRE(found);
}

TEST_CASE("fetch_content parses with url and tag properties")
{
  const std::string source = R"(
    project "app" {
      fetch_content fmt {
        url "https://github.com/fmtlib/fmt.git"
        tag "10.2.1"
      }
    }
  )";

  Melon::Lexer lexer(source);
  auto         tokens = lexer.tokenize();

  REQUIRE(lexer.diagnostics().empty());

  Melon::ASTContext context;
  Melon::Parser     parser(context, std::move(tokens));

  auto unit = parser.parse();

  REQUIRE(parser.diagnostics().empty());

  auto* project = dynamic_cast<Melon::ProjectNode*>(unit.statements[0]);
  REQUIRE(project != nullptr);
  REQUIRE(project->statements.size() == 1);

  auto* fetch = dynamic_cast<Melon::FetchContentNode*>(project->statements[0]);
  REQUIRE(fetch != nullptr);
  REQUIRE(fetch->name.view() == "fmt");
  REQUIRE(fetch->properties.size() == 2);

  REQUIRE(fetch->properties[0]->name.view() == "url");
  REQUIRE(fetch->properties[1]->name.view() == "tag");

  auto* url_value = dynamic_cast<Melon::LiteralNode*>(fetch->properties[0]->value);
  REQUIRE(url_value != nullptr);
  REQUIRE(std::get<std::string>(url_value->value) == "https://github.com/fmtlib/fmt.git");
}

TEST_CASE("fetch_content without identifier name emits ExpectedFetchContentName")
{
  const std::string source = R"(
    project "app" {
      fetch_content {
        url "x"
      }
    }
  )";

  Melon::Lexer lexer(source);
  auto         tokens = lexer.tokenize();

  REQUIRE(lexer.diagnostics().empty());

  Melon::ASTContext context;
  Melon::Parser     parser(context, std::move(tokens));

  (void)parser.parse();

  const auto& diags = parser.diagnostics();
  REQUIRE(!diags.empty());

  bool found = false;
  for (const auto& diag : diags)
  {
    if (diag.code == Melon::DiagnosticCode::ExpectedFetchContentName)
    {
      found = true;
      break;
    }
  }
  REQUIRE(found);
}

TEST_CASE("fetch_content body without opening brace emits ExpectedOpeningBrace")
{
  const std::string source = R"(
    project "app" {
      fetch_content fmt
    }
  )";

  Melon::Lexer lexer(source);
  auto         tokens = lexer.tokenize();

  REQUIRE(lexer.diagnostics().empty());

  Melon::ASTContext context;
  Melon::Parser     parser(context, std::move(tokens));

  (void)parser.parse();

  const auto& diags = parser.diagnostics();
  REQUIRE(!diags.empty());

  bool found = false;
  for (const auto& diag : diags)
  {
    if (diag.code == Melon::DiagnosticCode::ExpectedOpeningBrace)
    {
      found = true;
      break;
    }
  }
  REQUIRE(found);
}

TEST_CASE("include and fetch_content parse outside a project as top-level statements")
{
  const std::string source = R"(
    include "global.cmake"
    fetch_content spdlog {
      url "https://github.com/gabime/spdlog.git"
      tag "v1.13.0"
    }
  )";

  Melon::Lexer lexer(source);
  auto         tokens = lexer.tokenize();

  REQUIRE(lexer.diagnostics().empty());

  Melon::ASTContext context;
  Melon::Parser     parser(context, std::move(tokens));

  auto unit = parser.parse();

  REQUIRE(parser.diagnostics().empty());
  REQUIRE(unit.statements.size() == 2);

  REQUIRE(dynamic_cast<Melon::IncludeNode*>(unit.statements[0]) != nullptr);

  auto* fetch = dynamic_cast<Melon::FetchContentNode*>(unit.statements[1]);
  REQUIRE(fetch != nullptr);
  REQUIRE(fetch->name.view() == "spdlog");
  REQUIRE(fetch->properties.size() == 2);
}
