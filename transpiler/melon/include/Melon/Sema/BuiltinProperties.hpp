#pragma once

#include <string_view>
#include <vector>

#include <Melon/Sema/PropertySchema.hpp>
#include <Melon/Support/StringInterner.hpp>

namespace Melon
{

class BuiltinProperties
{
public:
  explicit BuiltinProperties(StringInterner& interner);

  [[nodiscard]]
  auto schemas() const -> const std::vector<PropertySchema>&;

  [[nodiscard]]
  auto find(InternedString name) const -> const PropertySchema*;

  [[nodiscard]]
  auto names() const -> std::vector<std::string_view>;

private:
  std::vector<PropertySchema> m_schemas;
};

} // namespace Melon
