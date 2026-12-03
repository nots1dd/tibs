#pragma once

#include <algorithm>
#include <array>
#include <filesystem>
#include <string>
#include <vector>

namespace Tibs::Package
{

namespace detail
{

//
// Collect library files from <dir>/lib and <dir>/lib64 (static, shared and
// Windows import libraries), optionally filtered by stem. Used by both native
// source detectors: conan calls it with an empty filter (the package folder is
// private, so everything belongs to the package), vcpkg with the port's name
// stems (the triplet lib/ is shared). Output is sorted for a deterministic
// prelude.
//
inline auto scan_libraries(const std::filesystem::path& dir,
                           const std::vector<std::string>& stems)
  -> std::vector<std::filesystem::path>
{
  std::vector<std::filesystem::path> libraries;

  constexpr std::array<const char*, 2> lib_dirs{"lib", "lib64"};
  constexpr std::array<const char*, 4> extensions{".a", ".so", ".dylib", ".lib"};

  std::error_code ec;

  for (const char* sub_dir : lib_dirs)
  {
    const auto lib_dir = dir / sub_dir;

    if (!std::filesystem::is_directory(lib_dir, ec))
    {
      continue;
    }

    for (const auto& entry : std::filesystem::directory_iterator(lib_dir, ec))
    {
      if (!entry.is_regular_file())
      {
        continue;
      }

      const auto is_library = [&]
      {
        const auto extension = entry.path().extension();

        for (const char* expected : extensions)
        {
          if (extension == expected)
          {
            return true;
          }
        }

        return false;
      }();

      if (!is_library)
      {
        continue;
      }

      if (!stems.empty())
      {
        auto stem = entry.path().stem().string();

        if (stem.starts_with("lib"))
        {
          stem = stem.substr(3);
        }

        const auto matched =
          std::find(stems.begin(), stems.end(), stem) != stems.end();

        if (!matched)
        {
          continue;
        }
      }

      libraries.push_back(entry.path());
    }
  }

  std::sort(libraries.begin(), libraries.end());

  return libraries;
}

} // namespace detail

} // namespace Tibs::Package
