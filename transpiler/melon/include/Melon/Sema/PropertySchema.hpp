#pragma once

#include <Melon/Sema/SemanticType.hpp>
#include <Melon/Sema/Symbol.hpp>
#include <Melon/Support/InternedString.hpp>

namespace Melon
{

struct PropertySchema
{
  InternedString name;

  SemanticType type = SemanticType::Invalid;

  bool array = false;

  //
  // identifier semantic restrictions
  //

  bool requires_symbol_kind = false;

  bool supports_visibility = false;

  SymbolKind symbol_kind = SymbolKind::Target;
};

} // namespace Melon
