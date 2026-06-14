#include <Melon/Support/SuggestionEngine.hpp>

#include <limits>

#include <Melon/Support/StringDistance.hpp>

namespace Melon
{

auto nearest_string(std::string_view input, std::span<const std::string_view> candidates,
                    size_t max_distance)

  -> std::optional<std::string_view>
{
  size_t best_distance = std::numeric_limits<size_t>::max();

  std::optional<std::string_view> best;

  for (auto candidate : candidates)
  {
    size_t distance = levenshtein_distance(input, candidate);

    if (distance < best_distance)
    {
      best_distance = distance;
      best          = candidate;
    }
  }

  if (best_distance > max_distance)
  {
    return std::nullopt;
  }

  return best;
}

} // namespace Melon
