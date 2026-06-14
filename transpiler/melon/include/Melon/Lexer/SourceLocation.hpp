#pragma once

#include <cstddef>

namespace Melon
{

struct SourceLocation
{
  size_t index = 0;

  size_t line   = 1;
  size_t column = 1;
};

} // namespace Melon
