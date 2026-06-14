#pragma once

#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include <Melon/AST/ASTContext.hpp>
#include <Melon/Sema/Scope.hpp>
#include <Melon/Sema/SymbolTable.hpp>

namespace Melon
{

struct ScopedSymbolReference
{
  InternedString name;

  std::string qualified_name;

  Symbol* symbol = nullptr;
};

struct SemanticContext
{
  explicit SemanticContext(ASTContext& ast_context)

      : ast(ast_context)
  {
  }

  ASTContext& ast;

  SymbolTable symbols;

  template <typename Node>
  auto make_scope(Node& node, ScopeKind kind, Scope* parent) -> Scope*
  {
    auto scope = std::make_unique<Scope>(kind, parent);
    auto* ptr  = scope.get();

    m_scopes.push_back(std::move(scope));
    m_node_scopes[&node] = ptr;

    return ptr;
  }

  auto scope_for(ASTNode& node) -> Scope*
  {
    auto found = m_node_scopes.find(&node);

    if (found == m_node_scopes.end())
    {
      return nullptr;
    }

    return found->second;
  }

  auto register_symbol_reference(InternedString name, std::string qualified_name,
                                 Symbol* symbol) -> void
  {
    m_references.push_back({.name = name,
                            .qualified_name = std::move(qualified_name),
                            .symbol = symbol});
  }

  auto references_for(InternedString name) const -> std::vector<ScopedSymbolReference>
  {
    std::vector<ScopedSymbolReference> result;

    for (const auto& reference : m_references)
    {
      if (reference.name == name)
      {
        result.push_back(reference);
      }
    }

    return result;
  }

private:
  std::vector<std::unique_ptr<Scope>> m_scopes;

  std::unordered_map<ASTNode*, Scope*> m_node_scopes;

  std::vector<ScopedSymbolReference> m_references;
};

} // namespace Melon
