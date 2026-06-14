#include <catch2/catch_test_macros.hpp>

#include <Melon/AST/ASTContext.hpp>
#include <Melon/Lexer/Lexer.hpp>
#include <Melon/Parser/Parser.hpp>

#include <Melon/Sema/Passes/BindingPass.hpp>
#include <Melon/Sema/Passes/DeclarationPass.hpp>

TEST_CASE("unresolved identifiers emit diagnostics")
{
  const std::string source =
    R"(
      project "app" {

        executable "hello" {
          depends foo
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

  Melon::SemanticContext sema{context};

  Melon::BindingPass pass{sema};

  pass.run(unit);

  const auto& diagnostics = pass.diagnostics();

  REQUIRE_FALSE(diagnostics.empty());
  REQUIRE(diagnostics[0].code == Melon::DiagnosticCode::UnresolvedIdentifier);
}

TEST_CASE("unresolved identifier close to a sibling is suggested via string distance")
{
  const std::string source =
    R"(
      project "app" {

        static_library "core" {}

        executable "hello" {
          depends [
            coree
          ]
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

  Melon::SemanticContext sema{context};

  Melon::DeclarationPass declarations{sema};

  declarations.run(unit);

  REQUIRE(declarations.diagnostics().empty());

  Melon::BindingPass bindings{sema};

  bindings.run(unit);

  const auto& diagnostics = bindings.diagnostics();

  REQUIRE_FALSE(diagnostics.empty());
  REQUIRE(diagnostics[0].code == Melon::DiagnosticCode::UnresolvedIdentifier);
  REQUIRE(diagnostics[0].help.has_value());
  REQUIRE(diagnostics[0].help->find("core") != std::string::npos);
}
