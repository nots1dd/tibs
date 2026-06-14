#include <catch2/catch_test_macros.hpp>

#include <Melon/Lexer/Lexer.hpp>
#include <Melon/Parser/Parser.hpp>

#include <random>

TEST_CASE("randomized parser fuzzing does not crash")
{
  constexpr size_t iterations = 100;

  constexpr size_t input_size = 2048;

  std::mt19937 rng(1337);

  std::uniform_int_distribution<int> distribution(0, 255);

  for (size_t i = 0; i < iterations; ++i)
  {
    std::string input;

    input.reserve(input_size);

    for (size_t j = 0; j < input_size; ++j)
    {
      input += static_cast<char>(distribution(rng));
    }

    Melon::Lexer lexer(input);

    auto tokens = lexer.tokenize();

    Melon::ASTContext context;

    Melon::Parser parser(context, std::move(tokens));

    REQUIRE_NOTHROW(parser.parse());
  }
}

TEST_CASE("missing braces emit diagnostics")
{
  const std::string source =
    R"(
        project "engine" {

            executable "editor" {

        )";

  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();

  Melon::ASTContext context;

  Melon::Parser parser(context, std::move(tokens));

  parser.parse();

  REQUIRE_FALSE(parser.diagnostics().empty());
}

TEST_CASE("unexpected eof does not crash parser")
{
  const std::string source =
    R"(
        project "engine"
        )";

  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();

  Melon::ASTContext context;

  Melon::Parser parser(context, std::move(tokens));

  REQUIRE_NOTHROW(parser.parse());
}

TEST_CASE("invalid nested structures recover correctly")
{
  const std::string source =
    R"(
        project "engine" {

            executable {

                @@@

            }

            static_library "core" {

            }
        }
        )";

  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();

  Melon::ASTContext context;

  Melon::Parser parser(context, std::move(tokens));

  auto unit = parser.parse();

  REQUIRE_NOTHROW(parser.parse());
  REQUIRE_FALSE(parser.diagnostics().empty());
}
