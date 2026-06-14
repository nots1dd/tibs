#include <Melon/Sema/Scope.hpp>

namespace Melon
{

Scope::Scope(ScopeKind kind, Scope* parent)

    : m_kind(kind), m_parent(parent)
{
}

auto Scope::insert(Symbol symbol)

  -> bool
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

auto Scope::local_names() const -> std::vector<std::string_view>
{
  std::vector<std::string_view> result;

  result.reserve(m_symbols.size());

  for (const auto& [name, symbol] : m_symbols)
  {
    result.push_back(name.view());
  }

  return result;
}

auto Scope::local_names_of_kind(SymbolKind kind) const -> std::vector<std::string_view>
{
  std::vector<std::string_view> result;

  for (const auto& [name, symbol] : m_symbols)
  {
    if (symbol.kind == kind)
    {
      result.push_back(name.view());
    }
  }

  return result;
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

auto Scope::visible_names_of_kind(SymbolKind kind) const -> std::vector<std::string_view>
{
  std::vector<std::string_view> result;

  for (const auto* scope = this; scope != nullptr; scope = scope->m_parent)
  {
    for (const auto& [name, symbol] : scope->m_symbols)
    {
      if (symbol.kind == kind)
      {
        result.push_back(name.view());
      }
    }
  }

  return result;
}

auto Scope::lookup_qualified(const std::vector<InternedString>& parts)

  -> Symbol*
{
  //
  // invalid path
  //

  if (parts.empty())
  {
    return nullptr;
  }

  //
  // start lookup from current scope
  //

  Symbol* current_symbol = lookup(parts.front());

  //
  // first path segment may be inherited from
  // parent scopes.
  //

  if (!current_symbol)
  {
    return nullptr;
  }

  if (parts.size() == 1)
  {
    return current_symbol;
  }

  if (!current_symbol->nested_scope)
  {
    return nullptr;
  }

  Scope* current_scope = current_symbol->nested_scope;

  //
  // traverse nested namespace chain
  //

  for (size_t i = 1; i < parts.size(); ++i)
  {
    auto* symbol = current_scope->lookup_local(parts[i]);

    if (!symbol)
    {
      return nullptr;
    }

    current_symbol = symbol;

    if (i + 1 == parts.size())
    {
      return current_symbol;
    }

    if (!symbol->nested_scope)
    {
      return nullptr;
    }

    current_scope = symbol->nested_scope;
  }

  return current_symbol;
}

} // namespace Melon
