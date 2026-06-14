#pragma once

#include <Melon/AST/ASTNode.hpp>
#include <Melon/Support/InternedString.hpp>

namespace Melon
{

// forward decl of Melon/Sema/Scope.hpp
class Scope;

enum class SymbolKind
{
  Project,
  Namespace,
  Target,
  Property,
  Variable
};

struct Symbol
{
  SymbolKind kind;

  InternedString name;

  Scope* nested_scope = nullptr;

  ASTNode* declaration = nullptr;
};

} // namespace Melon
