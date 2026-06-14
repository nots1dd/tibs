#include <catch2/catch_test_macros.hpp>

#include <Melon/AST/ASTPrinter.hpp>
#include <Melon/Lexer/Lexer.hpp>
#include <Melon/Parser/Parser.hpp>

TEST_CASE("simple project snapshot")
{
  const std::string source =
    R"(
            project "demo" {

                executable "app" {

                    sources [
                        "main.cpp"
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

  const std::string snapshot = Melon::ASTPrinter::to_string(unit);

  const std::string expected =
    R"(Project("demo")
  Target("app")
    Property("sources")
      Array
        string("main.cpp")
)";

  REQUIRE(snapshot == expected);
}
