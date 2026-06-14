#include <catch2/catch_test_macros.hpp>

#include <Melon/Lexer/Lexer.hpp>

TEST_CASE("unicode input does not crash")
{
  const std::string source =
    R"(
      project "こんにちは"
      executable "привет"
      )";

  Melon::Lexer lexer(source);

  REQUIRE_NOTHROW(lexer.tokenize());
}

TEST_CASE("null bytes do not crash lexer")
{
  std::string source("project\0\"hello\"\0", 17);

  Melon::Lexer lexer(source);

  REQUIRE_NOTHROW(lexer.tokenize());
}

TEST_CASE("crlf newlines maintain correct line tracking")
{
  const std::string source = "project \"hello\"\r\n"
                             "executable \"app\"\r\n";

  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();

  REQUIRE(tokens.size() >= 4);
  REQUIRE(tokens[0].span.begin.line == 1);
  REQUIRE(tokens[2].span.begin.line == 2);
}

TEST_CASE("mixed valid and invalid tokens recover correctly")
{
  const std::string source =
    R"(
        project @@@ "hello"
        executable ### "app"
        )";

  Melon::Lexer lexer(source);

  auto tokens = lexer.tokenize();

  REQUIRE_FALSE(tokens.empty());
  REQUIRE_FALSE(lexer.diagnostics().empty());
  REQUIRE(tokens.back().type == Melon::TokenType::EndOfFile);
}

TEST_CASE("eof during escape sequence emits diagnostic")
{
  const std::string source = "\"hello\\";

  Melon::Lexer lexer(source);

  lexer.tokenize();

  const auto& diagnostics = lexer.diagnostics();

  REQUIRE_FALSE(diagnostics.empty());
}

TEST_CASE("multiple malformed strings do not crash")
{
  const std::string source =
    R"(
        "unterminated
        "another\
        "more invalid
        )";

  Melon::Lexer lexer(source);

  REQUIRE_NOTHROW(lexer.tokenize());
  REQUIRE_FALSE(lexer.diagnostics().empty());
}

TEST_CASE("deeply nested punctuation remains stable")
{
  std::string source;

  for (int i = 0; i < 5000; ++i)
  {
    source += "{";
  }

  for (int i = 0; i < 5000; ++i)
  {
    source += "}";
  }

  Melon::Lexer lexer(source);

  REQUIRE_NOTHROW(lexer.tokenize());
}

TEST_CASE("lexer survives repeated invalid bytes")
{
  std::string source;

  for (int i = 0; i < 4096; ++i)
  {
    source += static_cast<char>(0xFF);
  }

  Melon::Lexer lexer(source);

  REQUIRE_NOTHROW(lexer.tokenize());
}

TEST_CASE("lexer survives alternating valid invalid sequences")
{
  std::string source;

  for (int i = 0; i < 1000; ++i)
  {

    source += "project ";
    source += "@@@ ";
    source += "\"hello\" ";
  }

  Melon::Lexer lexer(source);

  REQUIRE_NOTHROW(lexer.tokenize());
  REQUIRE_FALSE(lexer.diagnostics().empty());
}
