#pragma once

#include <deque>
#include <string>
#include <string_view>
#include <unordered_map>

#include <Melon/Support/InternedString.hpp>

namespace Melon
{

class StringInterner
{
public:
  auto intern(std::string_view value) -> InternedString
  {
    auto found = m_lookup.find(value);

    if (found != m_lookup.end())
    {
      return InternedString(found->second);
    }

    auto& stored = m_storage.emplace_back(value);

    m_lookup.emplace(stored, &stored);

    return InternedString(&stored);
  }

private:
  std::deque<std::string> m_storage;

  std::unordered_map<std::string_view, const std::string*> m_lookup;
};

} // namespace Melon
