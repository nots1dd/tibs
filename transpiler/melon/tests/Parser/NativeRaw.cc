#include <catch2/catch_test_macros.hpp>

#include <Melon/AST/ASTContext.hpp>
#include <Melon/AST/NativeBlockNode.hpp>
#include <Melon/AST/ProjectNode.hpp>
#include <Melon/AST/TargetNode.hpp>
#include <Melon/Diagnostics/ErrorCodes.hpp>
#include <Melon/Lexer/Lexer.hpp>
#include <Melon/Parser/Parser.hpp>

TEST_CASE("raw native block parses inside target")
{
  const std::string source = R"(
    project "app" {
      executable "app" {
        raw {
          option(ENABLE_TESTS "Enable tests" ON)
          include(GNUInstallDirs)
        }
      }
    }
  )";

  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();

  REQUIRE(lexer.diagnostics().empty());

  Melon::ASTContext context;

  Melon::Parser parser(context, std::move(tokens));

  auto unit = parser.parse();

  REQUIRE(parser.diagnostics().empty());

  auto* project = dynamic_cast<Melon::ProjectNode*>(unit.statements[0]);
  REQUIRE(project != nullptr);

  auto* target = dynamic_cast<Melon::TargetNode*>(project->statements[0]);
  REQUIRE(target != nullptr);

  auto* raw = dynamic_cast<Melon::NativeBlockNode*>(target->statements[0]);
  REQUIRE(raw != nullptr);
  REQUIRE(raw->code.find("option(ENABLE_TESTS") != std::string::npos);
  REQUIRE(raw->code.find("include(GNUInstallDirs)") != std::string::npos);
}

TEST_CASE("raw block preprocessor rewrites @WS:N inside the lexeme - sticky")
{
  //
  // a single @WS:2 should apply to every following code line until cleared
  //
  const std::string source = R"(
    project "app" {
      executable "app" {
        raw {
            @WS:2
                set(X 1)
                set(Y 2)
                set(Z 3)
        }
      }
    }
  )";

  Melon::Lexer lexer(source);
  auto         tokens = lexer.tokenize();
  REQUIRE(lexer.diagnostics().empty());

  Melon::ASTContext context;
  Melon::Parser     parser(context, std::move(tokens));
  auto              unit = parser.parse();

  REQUIRE(parser.diagnostics().empty());

  auto* project = dynamic_cast<Melon::ProjectNode*>(unit.statements[0]);
  REQUIRE(project != nullptr);

  auto* target = dynamic_cast<Melon::TargetNode*>(project->statements[0]);
  REQUIRE(target != nullptr);

  auto* raw = dynamic_cast<Melon::NativeBlockNode*>(target->statements[0]);
  REQUIRE(raw != nullptr);

  REQUIRE(raw->code.find("\n  set(X 1)") != std::string::npos);
  REQUIRE(raw->code.find("\n  set(Y 2)") != std::string::npos);
  REQUIRE(raw->code.find("\n  set(Z 3)") != std::string::npos);
  REQUIRE(raw->code.find("@WS") == std::string::npos);
}

TEST_CASE("unknown @ directive in raw block surfaces as a parser diagnostic")
{
  const std::string source = R"(
    project "app" {
      raw {
        @NOPE
        set(X 1)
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
    if (diag.code == Melon::DiagnosticCode::UnknownRawDirective)
    {
      found = true;
      break;
    }
  }
  REQUIRE(found);
}

