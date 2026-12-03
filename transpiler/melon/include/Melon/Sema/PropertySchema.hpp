#pragma once

#include <Melon/Sema/SemanticType.hpp>
#include <Melon/Sema/Symbol.hpp>
#include <Melon/Support/InternedString.hpp>

namespace Melon
{

//
// which enclosing blocks a property may appear in. Project-scope properties
// (version, languages, defaults) are valid directly inside `project`;
// target-scope properties inside a target body.
//

enum class PropertyScope
{
  Project,
  ProjectAndTarget,
  Target,
};

struct PropertySchema
{
  InternedString name;

  //
  // SemanticType::Any means per-element validation: the property accepts a
  // heterogeneous mix and the validation pass checks each element itself
  // (used by `deps`, which mixes target / dependency identifiers with raw
  // system-library strings).
  //

  SemanticType type = SemanticType::Invalid;

  bool array = false;

  bool supports_visibility = false;

  PropertyScope scope = PropertyScope::Target;
};

} // namespace Melon
