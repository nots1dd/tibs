#include <catch2/catch_test_macros.hpp>

#include <Melon/Lexer/Lexer.hpp>

TEST_CASE("multiline token spans are correct") {

    const std::string source =
        R"(project "hello"

        executable "app"
        )";

    Melon::Lexer lexer(source);

    auto tokens = lexer.tokenize();

    REQUIRE(tokens.size() >= 5);

    REQUIRE(
        tokens[0].span.begin.line == 1
    );

    REQUIRE(
        tokens[2].span.begin.line == 3
    );
}

TEST_CASE("multiline whitespace is handled correctly") {

    const std::string source =
        "\n\n\nproject";

    Melon::Lexer lexer(source);

    auto tokens = lexer.tokenize();

    REQUIRE(tokens.size() >= 2);

    REQUIRE(
        tokens[0].span.begin.line == 4
    );
}
