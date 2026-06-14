#include <Melon/Diagnostics/TerminalSupport.hpp>

#include <cstdlib>
#include <string>

namespace Melon
{

auto terminal_supports_color() -> bool
{
  const char* term = std::getenv("TERM");

  if (!term)
  {
    return false;
  }

  return std::string(term) != "dumb";
}

auto terminal_supports_unicode() -> bool { return terminal_supports_color(); }

} // namespace Melon
