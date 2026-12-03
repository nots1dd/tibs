#pragma once

#include <string_view>
#include <unordered_map>
#include <vector>

#include <Melon/Sema/ScopeKind.hpp>
#include <Melon/Sema/Symbol.hpp>

namespace Melon
{

class Scope
{
public:
  Scope(ScopeKind kind, Scope* parent = nullptr);

  auto insert(Symbol symbol) -> bool;

  auto lookup(InternedString name)

    -> Symbol*;

  auto lookup_local(InternedString name)

    -> Symbol*;

  //
  // suggestion-engine support: enumerate candidate identifier names visible
  // from this scope so callers can surface fix-it hints.
  //

  [[nodiscard]]
  auto visible_names() const -> std::vector<std::string_view>;

private:
  ScopeKind m_kind;

  Scope* m_parent;

  std::unordered_map<InternedString, Symbol> m_symbols;
};

} // namespace Melon
