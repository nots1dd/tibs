#pragma once

#include <memory>

#include <Melon/AST/ASTContext.hpp>
#include <Melon/AST/TranslationUnit.hpp>
#include <Melon/Diagnostics/Diagnostic.hpp>

namespace Melon
{

struct ParseResult
{
  std::unique_ptr<ASTContext> context;

  TranslationUnit unit;

  std::vector<Diagnostic> diagnostics;
};

} // namespace Melon
