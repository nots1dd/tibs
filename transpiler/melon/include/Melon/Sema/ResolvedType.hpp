#pragma once

#include <Melon/Sema/SemanticType.hpp>

namespace Melon
{

struct ResolvedType
{
  SemanticType kind = SemanticType::Invalid;

  SemanticType element_type = SemanticType::Invalid;

  [[nodiscard]]
  auto is_array() const -> bool
  {
    return kind == SemanticType::Array;
  }
};

} // namespace Melon
