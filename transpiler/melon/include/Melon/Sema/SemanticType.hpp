#pragma once

#include <string_view>

namespace Melon
{

enum class SemanticType
{
  Invalid,

  String,
  Boolean,
  Number,
  Identifier,

  Array
};

[[nodiscard]]
auto semantic_type_name(SemanticType type) -> std::string_view;

} // namespace Melon
