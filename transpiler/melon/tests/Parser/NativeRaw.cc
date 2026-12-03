#include <catch2/catch_test_macros.hpp>

#include <Melon/AST/ASTContext.hpp>
#include <Melon/AST/NativeBlockNode.hpp>
#include <Melon/AST/ProjectNode.hpp>
#include <Melon/AST/TargetNode.hpp>
#include <Melon/Diagnostics/ErrorCodes.hpp>
#include <Melon/Lexer/Lexer.hpp>
#include <Melon/Parser/Parser.hpp>

TEST_CASE("tagged raw block parses inside target")
{
  const std::string source = R"(
    project "app" {
      executable "app" {
        raw cmake {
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
  REQUIRE(raw->backend_tag.view() == "cmake");
  REQUIRE(raw->code.find("option(ENABLE_TESTS") != std::string::npos);
  REQUIRE(raw->code.find("include(GNUInstallDirs)") != std::string::npos);
}

TEST_CASE("raw blocks dedent to the shallowest line")
{
  const std::string source = R"(
    project "app" {
      executable "app" {
        raw cmake {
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

  //
  // shallowest content line is `set(Z 3)` at two spaces: every line dedents
  // by two, and the writer's block indentation disappears entirely.
  //

  REQUIRE(raw->code.find("\nset(Z 3)\n") != std::string::npos);
  REQUIRE(raw->code.find("\n  set(X 1)\n") != std::string::npos);
  REQUIRE(raw->code.find("\n      set(Y 2)\n") != std::string::npos);
}

TEST_CASE("untagged v1-style raw block is a hard error")
{
  const std::string source = R"(
    project "app" {
      raw {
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
    if (diag.code == Melon::DiagnosticCode::ExpectedBackendTag)
    {
      found = true;
      break;
    }
  }

  REQUIRE(found);
}

TEST_CASE("@-directives are gone: @WS is just text inside a raw block")
{
  const std::string source = R"(
    project "app" {
      raw cmake {
        @WS:2
        set(X 1)
      }
    }
  )";

  Melon::Lexer lexer(source);
  auto         tokens = lexer.tokenize();
  REQUIRE(lexer.diagnostics().empty());

  Melon::ASTContext context;
  Melon::Parser     parser(context, std::move(tokens));
  auto              unit = parser.parse();

  //
  // no P-codes anymore: the block body passes through untouched (modulo
  // dedent), directives and all.
  //

  REQUIRE(parser.diagnostics().empty());

  auto* project = dynamic_cast<Melon::ProjectNode*>(unit.statements[0]);
  REQUIRE(project != nullptr);

  auto* raw = dynamic_cast<Melon::NativeBlockNode*>(project->statements[0]);
  REQUIRE(raw != nullptr);
  REQUIRE(raw->code.find("@WS:2") != std::string::npos);
}
