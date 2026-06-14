#include <Melon/Support/Glob.hpp>

#include <algorithm>
#include <regex>
#include <string>
#include <vector>
#include <span>

namespace Melon
{

namespace
{

namespace fs = std::filesystem;

//
// translate a single path segment (no '/' inside) containing `*` / `?` into
// an anchored regex. Other regex metacharacters are escaped so a segment
// like "+option.cc" treats the `+` and `.` as literals.
//

auto segment_to_regex(std::string_view segment) -> std::string
{
  std::string out;

  out.reserve(segment.size() * 2 + 2);

  out.push_back('^');

  for (char c : segment)
  {
    switch (c)
    {
      case '*':
        out.append("[^/]*");
        break;

      case '?':
        out.append("[^/]");
        break;

      //
      // escape POSIX regex metacharacters so they match literally. We do not
      // try to support bracket expressions in patterns, so `[` and `]` are
      // also escaped.
      //

      case '.':
      case '+':
      case '(':
      case ')':
      case '{':
      case '}':
      case '|':
      case '^':
      case '$':
      case '\\':
      case '[':
      case ']':
        out.push_back('\\');
        out.push_back(c);
        break;

      default:
        out.push_back(c);
        break;
    }
  }

  out.push_back('$');

  return out;
}

auto split_segments(const fs::path& pattern) -> std::vector<std::string>
{
  std::vector<std::string> result;

  for (const auto& part : pattern)
  {
    auto s = part.generic_string();

    if (!s.empty())
    {
      result.push_back(std::move(s));
    }
  }

  return result;
}

//
// "longest non-glob prefix" — walk segments from the front until the first
// one containing a wildcard. Returns the base path (the prefix joined back)
// and the remaining segments (those that still need pattern matching).
//

auto split_at_first_glob(const std::vector<std::string>& segments)

  -> std::pair<fs::path, std::vector<std::string>>
{
  fs::path base;

  std::vector<std::string> rest;

  std::size_t i = 0;

  //
  // POSIX absolute paths start with "/" — std::filesystem's iterator yields
  // that "/" as its own segment. Preserve it so the base path stays rooted.
  //

  if (!segments.empty() && segments.front() == "/")
  {
    base = "/";

    i = 1;
  }

  for (; i < segments.size(); ++i)
  {
    if (is_glob_pattern(segments[i]))
    {
      break;
    }

    base /= segments[i];
  }

  for (; i < segments.size(); ++i)
  {
    rest.push_back(segments[i]);
  }

  return {std::move(base), std::move(rest)};
}

//
// recursive matcher: at each step, the head segment is matched against
// directory entries of `current`. Three cases:
//
//   * head == "**" : zero-or-more segments. Try matching the tail at the
//     current level, AND try descending into each subdirectory while keeping
//     the "**" segment alive.
//
//   * tail empty   : a regular file whose name matches the head regex is a
//     final result. Directories with the same name are ignored (they cannot
//     end a source pattern).
//
//   * default      : a directory whose name matches the head regex becomes
//     a recursion base for the remaining segments.
//

auto match(const fs::path& current, std::span<const std::string> segments,
           std::vector<fs::path>& out) -> void
{
  if (!fs::exists(current) || !fs::is_directory(current))
  {
    return;
  }

  if (segments.empty())
  {
    return;
  }

  const auto& head = segments.front();

  std::span<const std::string> tail = segments.subspan(1);

  std::error_code ec;

  if (head == "**")
  {
    //
    // try matching tail at this level (** consumes zero segments).
    //

    if (tail.empty())
    {
      //
      // "**" with nothing after it: list every regular file under `current`.
      //

      for (auto it = fs::recursive_directory_iterator(current, ec);
           !ec && it != fs::recursive_directory_iterator(); it.increment(ec))
      {
        if (it->is_regular_file(ec))
        {
          out.push_back(it->path());
        }
      }

      return;
    }

    match(current, tail, out);

    //
    // descend one level while keeping `**` alive (consumes one segment per
    // recursion, terminates when no more subdirs exist).
    //

    for (const auto& entry : fs::directory_iterator(current, ec))
    {
      if (entry.is_directory(ec))
      {
        match(entry.path(), segments, out);
      }
    }

    return;
  }

  std::regex re(segment_to_regex(head));

  for (const auto& entry : fs::directory_iterator(current, ec))
  {
    const auto name = entry.path().filename().generic_string();

    if (!std::regex_match(name, re))
    {
      continue;
    }

    if (tail.empty())
    {
      if (entry.is_regular_file(ec))
      {
        out.push_back(entry.path());
      }
    }
    else if (entry.is_directory(ec))
    {
      match(entry.path(), tail, out);
    }
  }
}

} // namespace

auto is_glob_pattern(std::string_view path) -> bool
{
  return path.find_first_of("*?[") != std::string_view::npos;
}

auto expand_glob(const fs::path& pattern) -> std::vector<fs::path>
{
  const auto str = pattern.generic_string();

  if (!is_glob_pattern(str))
  {
    return {pattern};
  }

  const auto segments = split_segments(pattern);

  auto [base, rest] = split_at_first_glob(segments);

  if (rest.empty())
  {
    //
    // no wildcards remained after the split — shouldn't happen given
    // is_glob_pattern returned true, but degrade gracefully.
    //

    return {pattern};
  }

  std::vector<fs::path> results;

  match(base, std::span<const std::string>{rest}, results);

  std::ranges::sort(results);

  results.erase(std::unique(results.begin(), results.end()), results.end());

  return results;
}

} // namespace Melon
