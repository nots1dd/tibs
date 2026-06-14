#pragma once

#include <string>
#include <vector>

namespace Melon
{

class SourceManager
{
public:
  SourceManager(std::string filename, std::string source);

  [[nodiscard]] auto filename() const -> const std::string&;

  [[nodiscard]] auto line(size_t line_number) const -> const std::string&;

private:
  std::string m_filename;

  std::vector<std::string> m_lines;
};

} // namespace Melon
