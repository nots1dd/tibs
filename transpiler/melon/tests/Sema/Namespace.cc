#include <catch2/catch_test_macros.hpp>

#include <Melon/AST/ASTContext.hpp>
#include <Melon/AST/ArrayNode.hpp>
#include <Melon/AST/IdentifierNode.hpp>
#include <Melon/AST/NamespaceNode.hpp>
#include <Melon/AST/ProjectNode.hpp>
#include <Melon/AST/PropertyNode.hpp>
#include <Melon/AST/QualifiedIdentifierNode.hpp>
#include <Melon/AST/TargetNode.hpp>
#include <Melon/Lexer/Lexer.hpp>
#include <Melon/Parser/Parser.hpp>
#include <Melon/Sema/Passes/BindingPass.hpp>
#include <Melon/Sema/Passes/DeclarationPass.hpp>
#include <Melon/Sema/SemanticContext.hpp>

static auto parse_source(Melon::ASTContext& context, const std::string& source)
  -> Melon::TranslationUnit
{
  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();

  REQUIRE(lexer.diagnostics().empty());

  Melon::Parser parser(context, std::move(tokens));

  auto unit = parser.parse();

  REQUIRE(parser.diagnostics().empty());

  return unit;
}

TEST_CASE("duplicate target names are allowed in different namespaces")
{
  const std::string source = R"(
    project "app" {
      namespace one {
        executable "app" {}
      }

      namespace two {
        executable "app" {}
      }
    }
  )";

  Melon::ASTContext context;

  auto unit = parse_source(context, source);

  Melon::SemanticContext sema{context};
  Melon::DeclarationPass declarations{sema};

  declarations.run(unit);

  REQUIRE(declarations.diagnostics().empty());
}

TEST_CASE("duplicate target names are rejected in the same namespace")
{
  const std::string source = R"(
    project "app" {
      namespace one {
        executable "app" {}
        executable "app" {}
      }
    }
  )";

  Melon::ASTContext context;

  auto unit = parse_source(context, source);

  Melon::SemanticContext sema{context};
  Melon::DeclarationPass declarations{sema};

  declarations.run(unit);

  REQUIRE_FALSE(declarations.diagnostics().empty());
  REQUIRE(declarations.diagnostics()[0].code == Melon::DiagnosticCode::DuplicateTargetDeclaration);
}

TEST_CASE("qualified identifiers bind across namespaces")
{
  const std::string source = R"(
    project "app" {
      namespace core {
        executable "lexer" {}
      }

      namespace ui {
        executable "app" {
          depends [
            core::lexer
          ]
        }
      }
    }
  )";

  Melon::ASTContext context;

  auto unit = parse_source(context, source);

  Melon::SemanticContext sema{context};
  Melon::DeclarationPass declarations{sema};

  declarations.run(unit);

  REQUIRE(declarations.diagnostics().empty());

  Melon::BindingPass bindings{sema};

  bindings.run(unit);

  REQUIRE(bindings.diagnostics().empty());

  auto* project = dynamic_cast<Melon::ProjectNode*>(unit.statements[0]);
  REQUIRE(project != nullptr);

  auto* ui = dynamic_cast<Melon::NamespaceNode*>(project->statements[1]);
  REQUIRE(ui != nullptr);

  auto* app = dynamic_cast<Melon::TargetNode*>(ui->statements[0]);
  REQUIRE(app != nullptr);

  auto* depends = dynamic_cast<Melon::PropertyNode*>(app->statements[0]);
  REQUIRE(depends != nullptr);

  auto* array = dynamic_cast<Melon::ArrayNode*>(depends->value);
  REQUIRE(array != nullptr);

  auto* qualified = dynamic_cast<Melon::QualifiedIdentifierNode*>(array->elements[0]);
  REQUIRE(qualified != nullptr);
  REQUIRE(qualified->resolved_kind == Melon::SymbolKind::Target);

  auto* lexer = dynamic_cast<Melon::TargetNode*>(qualified->resolved_declaration);
  REQUIRE(lexer != nullptr);
  REQUIRE(lexer->qualified_name == "core__lexer");
}

TEST_CASE("out of scope identifiers suggest namespace-qualified target")
{
  const std::string source = R"(
    project "app" {
      namespace one {
        executable "app" {}
      }

      namespace two {
        executable "caller" {
          depends [
            app
          ]
        }
      }
    }
  )";

  Melon::ASTContext context;

  auto unit = parse_source(context, source);

  Melon::SemanticContext sema{context};
  Melon::DeclarationPass declarations{sema};

  declarations.run(unit);

  REQUIRE(declarations.diagnostics().empty());

  Melon::BindingPass bindings{sema};

  bindings.run(unit);

  const auto& diagnostics = bindings.diagnostics();

  REQUIRE_FALSE(diagnostics.empty());
  REQUIRE(diagnostics[0].code == Melon::DiagnosticCode::UnresolvedIdentifier);
  REQUIRE(diagnostics[0].labels.size() == 2);
  REQUIRE(diagnostics[0].help.has_value());
  REQUIRE(diagnostics[0].help->find("one::app") != std::string::npos);
}

TEST_CASE("qualified lookup reports non-namespace scope origins")
{
  const std::string source = R"(
    project "app" {
      namespace one {
        executable "app" {}

        executable "caller" {
          depends [
            app::missing
          ]
        }
      }
    }
  )";

  Melon::ASTContext context;

  auto unit = parse_source(context, source);

  Melon::SemanticContext sema{context};
  Melon::DeclarationPass declarations{sema};

  declarations.run(unit);

  REQUIRE(declarations.diagnostics().empty());

  Melon::BindingPass bindings{sema};

  bindings.run(unit);

  const auto& diagnostics = bindings.diagnostics();

  REQUIRE_FALSE(diagnostics.empty());
  REQUIRE(diagnostics[0].code == Melon::DiagnosticCode::InvalidQualifiedLookup);
  REQUIRE(diagnostics[0].labels.size() == 2);
  REQUIRE(diagnostics[0].labels[1].message == "symbol declared here");
}

TEST_CASE("qualified lookup reports unknown namespace segments")
{
  const std::string source = R"(
    project "app" {
      namespace one {
        executable "caller" {
          depends [
            missing::app
          ]
        }
      }
    }
  )";

  Melon::ASTContext context;

  auto unit = parse_source(context, source);

  Melon::SemanticContext sema{context};
  Melon::DeclarationPass declarations{sema};

  declarations.run(unit);

  REQUIRE(declarations.diagnostics().empty());

  Melon::BindingPass bindings{sema};

  bindings.run(unit);

  const auto& diagnostics = bindings.diagnostics();

  REQUIRE_FALSE(diagnostics.empty());
  REQUIRE(diagnostics[0].code == Melon::DiagnosticCode::UnknownNamespace);
}

TEST_CASE("unknown namespace close to an existing one is suggested via string distance")
{
  const std::string source = R"(
    project "app" {
      namespace networking {
        executable "client" {}
      }

      namespace audio {
        executable "caller" {
          depends [
            networkng::client
          ]
        }
      }
    }
  )";

  Melon::ASTContext context;

  auto unit = parse_source(context, source);

  Melon::SemanticContext sema{context};
  Melon::DeclarationPass declarations{sema};

  declarations.run(unit);

  REQUIRE(declarations.diagnostics().empty());

  Melon::BindingPass bindings{sema};

  bindings.run(unit);

  const auto& diagnostics = bindings.diagnostics();

  REQUIRE_FALSE(diagnostics.empty());
  REQUIRE(diagnostics[0].code == Melon::DiagnosticCode::UnknownNamespace);
  REQUIRE(diagnostics[0].help.has_value());
  REQUIRE(diagnostics[0].help->find("networking") != std::string::npos);
}

TEST_CASE("unresolved leaf in qualified path suggests a sibling via string distance")
{
  const std::string source = R"(
    project "app" {
      namespace utils {
        static_library "logging" {}
      }

      namespace app {
        executable "main" {
          depends [
            utils::loggng
          ]
        }
      }
    }
  )";

  Melon::ASTContext context;

  auto unit = parse_source(context, source);

  Melon::SemanticContext sema{context};
  Melon::DeclarationPass declarations{sema};

  declarations.run(unit);

  REQUIRE(declarations.diagnostics().empty());

  Melon::BindingPass bindings{sema};

  bindings.run(unit);

  const auto& diagnostics = bindings.diagnostics();

  REQUIRE_FALSE(diagnostics.empty());
  REQUIRE(diagnostics[0].code == Melon::DiagnosticCode::UnresolvedQualifiedIdentifier);
  REQUIRE(diagnostics[0].help.has_value());
  REQUIRE(diagnostics[0].help->find("logging") != std::string::npos);
}
