#pragma once

#include <unordered_map>

#include <Melon/Sema/Scope.hpp>
#include <Melon/Sema/Symbol.hpp>
#include <Melon/Support/InternedString.hpp>

namespace Melon
{

class SymbolTable
{
public:
  SymbolTable() = default;

  auto insert(Symbol symbol) -> bool;

  auto lookup(InternedString name) -> Symbol*;

  auto lookup_local(InternedString name) -> Symbol*;

  auto lookup_qualified(const std::vector<InternedString>& parts) -> Symbol*;

  auto global_scope() -> Scope&;

private:
  Scope m_global_scope{ScopeKind::Global};
};

} // namespace Melon
