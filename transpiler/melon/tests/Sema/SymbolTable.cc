#include <catch2/catch_test_macros.hpp>

#include <Melon/Support/StringInterner.hpp>

#include <Melon/Sema/Symbol.hpp>
#include <Melon/Sema/SymbolTable.hpp>

TEST_CASE("symbol table inserts and resolves symbols")
{
  Melon::StringInterner interner;

  auto name = interner.intern("app");

  Melon::SymbolTable table;

  Melon::Symbol symbol{.kind = Melon::SymbolKind::Target, .name = name, .declaration = nullptr};

  //
  // insertion succeeds
  //

  REQUIRE(table.insert(symbol));

  //
  // duplicate insertion fails
  //

  REQUIRE_FALSE(table.insert(symbol));

  //
  // lookup succeeds
  //

  auto* resolved = table.lookup(name);

  REQUIRE(resolved != nullptr);
  REQUIRE(resolved->kind == Melon::SymbolKind::Target);
}
