#pragma once

#include <string>
#include <string_view>

namespace Tibs::Package
{

//
// Shared small string helpers for the package layer (was: one trim() copy per
// source file — GitSource, ConanSource and VcpkgSource all carried their own).
//

//
// Trim leading/trailing whitespace (space, tab, CR, LF) from `text`.
//
inline auto trim(std::string_view text) -> std::string
{
  const auto begin = text.find_first_not_of(" \t\r\n");

  if (begin == std::string_view::npos)
  {
    return {};
  }

  const auto end = text.find_last_not_of(" \t\r\n");

  return std::string(text.substr(begin, end - begin + 1));
}

} // namespace Tibs::Package
