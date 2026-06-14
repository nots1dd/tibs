#include <Melon/CLI/FileUtils.hpp>

#include <fstream>
#include <sstream>
#include <stdexcept>

namespace Melon
{

auto read_file(const std::string& path) -> std::string
{
  std::ifstream file(path);

  if (!file.is_open())
  {
    throw std::runtime_error("[Melon::FileUtil] - failed to open file: " + path);
  }

  std::stringstream buffer;

  buffer << file.rdbuf();

  return buffer.str();
}

} // namespace Melon
