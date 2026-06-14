#include <catch2/catch_test_macros.hpp>

#include <Melon/AST/ASTContext.hpp>
#include <Melon/Lexer/Lexer.hpp>
#include <Melon/Parser/Parser.hpp>
#include <Melon/Sema/Passes/DeclarationPass.hpp>
#include <Melon/Sema/SemanticContext.hpp>

TEST_CASE("duplicate targets emit diagnostics")
{
  const std::string source =
    R"(
      executable "app" {}
      executable "app" {}
    )";

  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();

  Melon::ASTContext context;

  Melon::Parser parser(context, std::move(tokens));

  auto unit = parser.parse();

  REQUIRE(parser.diagnostics().empty());

  Melon::SemanticContext sema{context};

  Melon::DeclarationPass pass(sema);

  pass.run(unit);

  REQUIRE_FALSE(pass.diagnostics().empty());
  REQUIRE(pass.diagnostics()[0].message == "duplicate target declaration");
}
