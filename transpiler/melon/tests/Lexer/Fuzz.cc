#include <catch2/catch_test_macros.hpp>

#include <Melon/Lexer/Lexer.hpp>

#include <random>

TEST_CASE("randomized fuzz input does not crash")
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

    REQUIRE_NOTHROW(lexer.tokenize());
  }
}
