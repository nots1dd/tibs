#include <Melon/Eval/Value.hpp>

#include <charconv>
#include <sstream>
#include <system_error>

namespace Melon
{

auto value_type_name(const Value& value) -> std::string_view
{
  if (std::holds_alternative<bool>(value))
  {
    return "bool";
  }

  if (std::holds_alternative<std::int64_t>(value))
  {
    return "int";
  }

  if (std::holds_alternative<std::string>(value))
  {
    return "string";
  }

  return "array";
}

auto value_truthy(const Value& value) -> bool
{
  if (const auto* boolean = std::get_if<bool>(&value))
  {
    return *boolean;
  }

  if (const auto* number = std::get_if<std::int64_t>(&value))
  {
    return *number != 0;
  }

  if (const auto* string = std::get_if<std::string>(&value))
  {
    return !string->empty();
  }

  return !std::get<std::vector<std::string>>(value).empty();
}

auto value_render(const Value& value) -> std::string
{
  if (const auto* boolean = std::get_if<bool>(&value))
  {
    return *boolean ? "true" : "false";
  }

  if (const auto* number = std::get_if<std::int64_t>(&value))
  {
    return std::to_string(*number);
  }

  if (const auto* string = std::get_if<std::string>(&value))
  {
    return *string;
  }

  const auto& array = std::get<std::vector<std::string>>(value);

  std::string result;

  for (size_t i = 0; i < array.size(); ++i)
  {
    if (i != 0)
    {
      result += ' ';
    }

    result += array[i];
  }

  return result;
}

namespace
{

//
// parse `\d+(\.\d+)*` into numeric components. Returns false when the string
// is not version-shaped.
//

auto parse_version(std::string_view text, std::vector<std::int64_t>& out) -> bool
{
  if (text.empty())
  {
    return false;
  }

  size_t pos = 0;

  while (pos <= text.size())
  {
    const auto dot = text.find('.', pos);

    const auto piece = text.substr(pos, dot == std::string_view::npos ? dot : dot - pos);

    if (piece.empty())
    {
      return false;
    }

    std::int64_t component = 0;

    const auto conv =
      std::from_chars(piece.data(), piece.data() + piece.size(), component);

    if (conv.ec != std::errc{} || conv.ptr != piece.data() + piece.size())
    {
      return false;
    }

    out.push_back(component);

    if (dot == std::string_view::npos)
    {
      break;
    }

    pos = dot + 1;
  }

  return !out.empty();
}

} // namespace

auto value_equals(const Value& left, const Value& right) -> std::optional<bool>
{
  if (const auto* a = std::get_if<bool>(&left))
  {
    if (const auto* b = std::get_if<bool>(&right))
    {
      return *a == *b;
    }

    return std::nullopt;
  }

  if (const auto* a = std::get_if<std::int64_t>(&left))
  {
    if (const auto* b = std::get_if<std::int64_t>(&right))
    {
      return *a == *b;
    }

    return std::nullopt;
  }

  if (const auto* a = std::get_if<std::string>(&left))
  {
    if (const auto* b = std::get_if<std::string>(&right))
    {
      return *a == *b;
    }

    return std::nullopt;
  }

  if (const auto* a = std::get_if<std::vector<std::string>>(&left))
  {
    if (const auto* b = std::get_if<std::vector<std::string>>(&right))
    {
      return *a == *b;
    }
  }

  return std::nullopt;
}

auto value_compare(const Value& left, const Value& right) -> std::optional<int>
{
  if (const auto* a = std::get_if<std::int64_t>(&left))
  {
    if (const auto* b = std::get_if<std::int64_t>(&right))
    {
      return *a < *b ? -1 : (*a > *b ? 1 : 0);
    }

    return std::nullopt;
  }

  const auto* a = std::get_if<std::string>(&left);
  const auto* b = std::get_if<std::string>(&right);

  if (!a || !b)
  {
    return std::nullopt;
  }

  std::vector<std::int64_t> left_version;
  std::vector<std::int64_t> right_version;

  if (!parse_version(*a, left_version) || !parse_version(*b, right_version))
  {
    return std::nullopt;
  }

  const auto count = std::max(left_version.size(), right_version.size());

  for (size_t i = 0; i < count; ++i)
  {
    const auto l = i < left_version.size() ? left_version[i] : 0;
    const auto r = i < right_version.size() ? right_version[i] : 0;

    if (l != r)
    {
      return l < r ? -1 : 1;
    }
  }

  return 0;
}

} // namespace Melon
