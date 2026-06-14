#include <Melon/Diagnostics/SourceManager.hpp>

#include <sstream>

namespace Melon
{

SourceManager::SourceManager(std::string filename, std::string source)

    : m_filename(std::move(filename))
{
  std::stringstream stream(source);

  std::string line;

  while (std::getline(stream, line))
  {
    m_lines.push_back(line);
  }
}

auto SourceManager::filename() const -> const std::string& { return m_filename; }

auto SourceManager::line(size_t line_number) const -> const std::string&
{
  static const std::string empty;

  if (line_number == 0 || line_number > m_lines.size())
  {
    return empty;
  }

  return m_lines[line_number - 1];
}

} // namespace Melon
