#include <catch2/catch_test_macros.hpp>

#include <Melon/Sema/Scope.hpp>
#include <Melon/Support/StringInterner.hpp>

TEST_CASE("scope lookup finds parent symbols")
{
  Melon::StringInterner interner;

  Melon::Scope global(Melon::ScopeKind::Global);

  Melon::Symbol symbol{.kind = Melon::SymbolKind::Target};

  symbol.name = interner.intern("app");

  REQUIRE(global.insert(symbol));

  Melon::Scope child(Melon::ScopeKind::Namespace, &global);

  REQUIRE(child.lookup(symbol.name) != nullptr);
}
