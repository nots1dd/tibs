#include <Melon/Sema/SymbolTable.hpp>

namespace Melon
{

auto SymbolTable::insert(Symbol symbol) -> bool { return m_global_scope.insert(std::move(symbol)); }

auto SymbolTable::lookup(InternedString name) -> Symbol* { return m_global_scope.lookup(name); }

auto SymbolTable::lookup_local(InternedString name) -> Symbol*
{
  return m_global_scope.lookup_local(name);
}

auto SymbolTable::lookup_qualified(const std::vector<InternedString>& parts) -> Symbol*
{
  return m_global_scope.lookup_qualified(parts);
}

auto SymbolTable::global_scope() -> Scope& { return m_global_scope; }

} // namespace Melon
