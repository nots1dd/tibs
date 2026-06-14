#include <catch2/catch_test_macros.hpp>

#include <Melon/AST/ASTPrinter.hpp>
#include <Melon/Lexer/Lexer.hpp>
#include <Melon/Parser/Parser.hpp>

TEST_CASE("array snapshot")
{
  const std::string source =
    R"(
            sources [
                "a.cpp",
                "b.cpp",
                "c.cpp"
            ]
        )";

  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();
  Melon::ASTContext context;

  Melon::Parser parser(context, std::move(tokens));

  auto unit = parser.parse();

  REQUIRE(parser.diagnostics().empty());

  const auto snapshot = Melon::ASTPrinter::to_string(unit);

  const std::string expected =
    R"(Property("sources")
  Array
    string("a.cpp")
    string("b.cpp")
    string("c.cpp")
)";

  REQUIRE(snapshot == expected);
}
