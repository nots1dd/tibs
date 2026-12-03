#include <Melon/Sema/Scope.hpp>

namespace Melon
{

Scope::Scope(ScopeKind kind, Scope* parent)

    : m_kind(kind), m_parent(parent)
{
}

auto Scope::insert(Symbol symbol) -> bool
{
  return m_symbols.emplace(symbol.name, std::move(symbol)).second;
}

auto Scope::lookup(InternedString name)

  -> Symbol*
{
  //
  // local scope lookup
  //

  auto found = m_symbols.find(name);

  if (found != m_symbols.end())
  {
    return &found->second;
  }

  //
  // recursive parent lookup
  //

  if (m_parent)
  {
    return m_parent->lookup(name);
  }

  return nullptr;
}

auto Scope::lookup_local(InternedString name)

  -> Symbol*
{
  auto found = m_symbols.find(name);

  if (found == m_symbols.end())
  {
    return nullptr;
  }

  return &found->second;
}

auto Scope::visible_names() const -> std::vector<std::string_view>
{
  std::vector<std::string_view> result;

  for (const auto* scope = this; scope != nullptr; scope = scope->m_parent)
  {
    for (const auto& [name, symbol] : scope->m_symbols)
    {
      result.push_back(name.view());
    }
  }

  return result;
}

} // namespace Melon
