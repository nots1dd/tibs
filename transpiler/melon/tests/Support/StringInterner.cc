#include <catch2/catch_test_macros.hpp>

#include <Melon/Support/StringInterner.hpp>

TEST_CASE("interned strings share identity")
{
  Melon::StringInterner interner;

  auto a =
    interner.intern("sources");

  auto b =
    interner.intern("sources");

  REQUIRE(a == b);

  REQUIRE(
    a.raw() == b.raw()
  );
}
