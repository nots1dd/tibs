#include <Melon/Support/StringDistance.hpp>

#include <algorithm>
#include <vector>

namespace Melon
{

auto levenshtein_distance(std::string_view lhs, std::string_view rhs) -> size_t
{
  const size_t rows = lhs.size() + 1;
  const size_t cols = rhs.size() + 1;

  std::vector<size_t> costs(cols);

  for (size_t j = 0; j < cols; ++j)
  {
    costs[j] = j;
  }

  for (size_t i = 1; i < rows; ++i)
  {
    costs[0] = i;

    size_t corner = i - 1;

    for (size_t j = 1; j < cols; ++j)
    {
      size_t upper = costs[j];

      if (lhs[i - 1] == rhs[j - 1])
      {
        costs[j] = corner;
      }
      else
      {
        costs[j] = std::min({costs[j - 1], upper, corner}) + 1;
      }

      corner = upper;
    }
  }

  return costs.back();
}

} // namespace Melon
