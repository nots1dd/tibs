#pragma once

#include <Melon/AST/ASTContext.hpp>
#include <Melon/Sema/Scope.hpp>
#include <Melon/Sema/SymbolTable.hpp>

namespace Melon
{

//
// shared state for the semantic passes. v2 keeps one flat global scope for
// the whole project (root file plus every subdir child).
//

struct SemanticContext
{
  explicit SemanticContext(ASTContext& ast_context)

      : ast(ast_context)
  {
  }

  ASTContext& ast;

  SymbolTable symbols;
};

} // namespace Melon
