#pragma once

#include <optional>
#include <span>
#include <string_view>

namespace Melon
{

[[nodiscard]]
auto nearest_string(std::string_view input, std::span<const std::string_view> candidates,
                    size_t max_distance = 3)

  -> std::optional<std::string_view>;

} // namespace Melon
