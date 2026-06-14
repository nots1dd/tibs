#include <catch2/catch_test_macros.hpp>

#include <Melon/AST/ASTPrinter.hpp>
#include <Melon/Lexer/Lexer.hpp>
#include <Melon/Parser/Parser.hpp>

TEST_CASE("multiple property snapshot")
{
  const std::string source =
    R"(
            executable "app" {

                cpp_standard 23

                unity_build true

                warnings false
            }
        )";

  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();
  Melon::ASTContext context;

  Melon::Parser parser(context, std::move(tokens));

  auto unit = parser.parse();

  REQUIRE(parser.diagnostics().empty());

  const std::string snapshot = Melon::ASTPrinter::to_string(unit);

  const std::string expected =
    R"(Target("app")
  Property("cpp_standard")
    integer("23")
  Property("unity_build")
    boolean("true")
  Property("warnings")
    boolean("false")
)";

  REQUIRE(snapshot == expected);
}
