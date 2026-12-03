#pragma once

#include <Melon/AST/ASTNode.hpp>
#include <Melon/Support/InternedString.hpp>

namespace Melon
{

enum class SymbolKind
{
  Project,
  Target,
  Variable,
  Dependency,
  Generate
};

struct Symbol
{
  SymbolKind kind;

  InternedString name;

  ASTNode* declaration = nullptr;
};

} // namespace Melon
