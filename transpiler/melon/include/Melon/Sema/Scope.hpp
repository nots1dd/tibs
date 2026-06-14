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

  auto lookup_qualified(const std::vector<InternedString>& parts)

    -> Symbol*;

  //
  // suggestion-engine support: enumerate candidate identifier names in this
  // scope (and optionally walking the parent chain) so callers can surface
  // fix-it hints. The kind-filtered overloads narrow the
  // pool to one SymbolKind, which is what UnknownNamespace wants - it would
  // be confusing to suggest a target name when the parser expected a
  // namespace.
  //

  [[nodiscard]]
  auto local_names() const -> std::vector<std::string_view>;

  [[nodiscard]]
  auto local_names_of_kind(SymbolKind kind) const -> std::vector<std::string_view>;

  [[nodiscard]]
  auto visible_names() const -> std::vector<std::string_view>;

  [[nodiscard]]
  auto visible_names_of_kind(SymbolKind kind) const -> std::vector<std::string_view>;

private:
  ScopeKind m_kind;

  Scope* m_parent;

  std::unordered_map<InternedString, Symbol> m_symbols;
};

} // namespace Melon
