#include <Melon/Sema/BuiltinProperties.hpp>

namespace Melon
{

namespace
{

auto string_array(StringInterner& interner, std::string_view name, bool visibility = false)
  -> PropertySchema
{
  return {.name               = interner.intern(name),
          .type               = SemanticType::String,
          .array              = true,
          .supports_visibility = visibility,
          .scope              = PropertyScope::Target};
}

} // namespace

BuiltinProperties::BuiltinProperties(StringInterner& interner)
{
  //
  // target-scope properties
  //

  m_schemas.push_back(string_array(interner, "sources"));

  m_schemas.push_back(string_array(interner, "include_dirs", true));

  m_schemas.push_back(string_array(interner, "defines", true));

  m_schemas.push_back(string_array(interner, "compile_options", true));

  m_schemas.push_back(string_array(interner, "link_options", true));

  //
  // deps mixes target / dependency identifiers with raw system-library
  // strings, so element validation is per-element (SemanticType::Any).
  //

  m_schemas.push_back({.name                = interner.intern("deps"),
                       .type                = SemanticType::Any,
                       .array               = true,
                       .supports_visibility = true,
                       .scope               = PropertyScope::Target});

  m_schemas.push_back(string_array(interner, "aliases"));

  m_schemas.push_back({.name  = interner.intern("output_name"),
                       .type  = SemanticType::String,
                       .array = false,
                       .scope = PropertyScope::Target});

  m_schemas.push_back({.name  = interner.intern("install"),
                       .type  = SemanticType::Boolean,
                       .array = false,
                       .scope = PropertyScope::Target});

  //
  // shared project/target defaults
  //

  for (auto name : {"c_std", "cpp_std", "fortran_std"})
  {
    m_schemas.push_back({.name  = interner.intern(name),
                         .type  = SemanticType::Number,
                         .array = false,
                         .scope = PropertyScope::ProjectAndTarget});
  }

  m_schemas.push_back({.name  = interner.intern("pic"),
                       .type  = SemanticType::Boolean,
                       .array = false,
                       .scope = PropertyScope::ProjectAndTarget});

  //
  // project-scope properties
  //

  m_schemas.push_back({.name  = interner.intern("version"),
                       .type  = SemanticType::String,
                       .array = false,
                       .scope = PropertyScope::Project});

  m_schemas.push_back({.name  = interner.intern("languages"),
                       .type  = SemanticType::Identifier,
                       .array = true,
                       .scope = PropertyScope::Project});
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
