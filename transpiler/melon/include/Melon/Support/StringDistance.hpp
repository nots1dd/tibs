#pragma once

#include <string_view>

namespace Melon
{

[[nodiscard]]
auto levenshtein_distance(std::string_view lhs, std::string_view rhs) -> size_t;

} // namespace Melon
