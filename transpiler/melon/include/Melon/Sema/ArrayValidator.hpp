#pragma once

#include <vector>

#include <Melon/AST/ArrayNode.hpp>
#include <Melon/Diagnostics/Diagnostic.hpp>
#include <Melon/Sema/PropertySchema.hpp>

namespace Melon
{

class ArrayValidator
{
public:
  static auto validate(PropertyNode& property, ArrayNode& array, const PropertySchema& schema,
                       std::vector<Diagnostic>& diagnostics) -> void;
};

} // namespace Melon
