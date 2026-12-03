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

  //
  // per-element validation: the property accepts a heterogeneous mix and
  // checks each element itself (used by `deps`, which mixes target /
  // dependency identifiers with raw system-library strings).
  //

  Any,

  Array
};

[[nodiscard]]
auto semantic_type_name(SemanticType type) -> std::string_view;

} // namespace Melon
