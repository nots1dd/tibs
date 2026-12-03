#pragma once

#include <string>
#include <string_view>

namespace Tibs::Package
{

//
// TOML basic-string escaping for the files tibs writes itself (tibs.lock and
// the cache index). Only the two escapes these writers can need are supported —
// backslash and double quote. URLs, refs and dependency names containing either
// character would otherwise produce corrupt TOML. The readers (toml++) unescape
// natively, so round-trips are exact.
//

inline auto toml_escape(std::string_view value) -> std::string
{
  std::string escaped;
  escaped.reserve(value.size());

  for (const char character : value)
  {
    if (character == '\\' || character == '"')
    {
      escaped.push_back('\\');
    }

    escaped.push_back(character);
  }

  return escaped;
}

} // namespace Tibs::Package
