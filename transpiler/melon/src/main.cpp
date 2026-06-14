#include <Melon/CLI/CLIApplication.hpp>

auto main(int argc, char** argv) -> int
{
  return Melon::CLIApplication{}.run(argc, argv);
}
