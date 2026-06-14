#pragma once

#include <functional>
#include <string>
#include <string_view>

namespace Melon
{

class InternedString
{
public:
  InternedString() = default;

  explicit InternedString(const std::string* value) : m_value(value) {}

  [[nodiscard]]
  auto view() const -> std::string_view
  {
    return m_value ? std::string_view(*m_value) : std::string_view{};
  }

  [[nodiscard]]
  auto c_str() const -> const char*
  {
    return m_value ? m_value->c_str() : "";
  }

  [[nodiscard]]
  auto raw() const -> const std::string*
  {
    return m_value;
  }

  [[nodiscard]]
  auto empty() const -> bool
  {
    return m_value == nullptr;
  }

  friend auto operator==(InternedString, InternedString) -> bool = default;

private:
  const std::string* m_value = nullptr;
};

} // namespace Melon

namespace std
{

template <>
struct hash<Melon::InternedString>
{
  auto operator()(const Melon::InternedString& value) const noexcept -> size_t
  {
    return std::hash<const void*>{}(value.raw());
  }
};

} // namespace std
