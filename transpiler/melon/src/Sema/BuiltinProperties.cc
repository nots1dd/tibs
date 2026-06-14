#include <Melon/Sema/BuiltinProperties.hpp>

namespace Melon
{

BuiltinProperties::BuiltinProperties(StringInterner& interner)
{
  m_schemas.push_back(
    {.name = interner.intern("sources"), .type = SemanticType::String, .array = true});

  m_schemas.push_back({.name                 = interner.intern("depends"),
                       .type                 = SemanticType::Identifier,
                       .array                = true,
                       .requires_symbol_kind = true,
                       .symbol_kind          = SymbolKind::Target});

  m_schemas.push_back(
    {.name = interner.intern("include_dirs"), .type = SemanticType::String, .array = true});

  m_schemas.push_back(
    {.name = interner.intern("defines"), .type = SemanticType::String, .array = true});

  m_schemas.push_back(
    {.name = interner.intern("compile_options"), .type = SemanticType::String, .array = true});

  m_schemas.push_back(
    {.name = interner.intern("link"), .type = SemanticType::String, .array = true});

  m_schemas.push_back(
    {.name = interner.intern("aliases"), .type = SemanticType::String, .array = true});

  //
  // language-standard scalars. CMake stores them as numbers, so the schema
  // type is Number rather than String. `array = false` keeps the parser/
  // validator from accepting `cpp_standard [ 23 ]`.
  //

  m_schemas.push_back(
    {.name = interner.intern("cpp_standard"), .type = SemanticType::Number, .array = false});

  m_schemas.push_back(
    {.name = interner.intern("c_standard"), .type = SemanticType::Number, .array = false});

  m_schemas.push_back(
    {.name = interner.intern("fortran_standard"), .type = SemanticType::Number, .array = false});
}

auto BuiltinProperties::schemas() const -> const std::vector<PropertySchema>& { return m_schemas; }

auto BuiltinProperties::find(InternedString name) const -> const PropertySchema*
{
  for (const auto& schema : m_schemas)
  {
    if (schema.name == name)
    {
      return &schema;
    }
  }

  return nullptr;
}

auto BuiltinProperties::names() const -> std::vector<std::string_view>
{
  std::vector<std::string_view> result;

  for (const auto& schema : m_schemas)
  {
    result.push_back(schema.name.view());
  }

  return result;
}

} // namespace Melon
