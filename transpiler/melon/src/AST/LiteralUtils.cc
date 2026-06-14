#include <Melon/AST/LiteralUtils.hpp>
#include <sstream>

namespace Melon
{

auto literal_type_name(const LiteralNode& literal) -> std::string
{
  switch (literal.type)
  {
    case LiteralType::String:
      return "string";

    case LiteralType::Integer:
      return "integer";

    case LiteralType::Boolean:
      return "boolean";
  }

  return "unknown";
}

auto literal_to_string(const LiteralNode& literal) -> std::string
{
  return std::visit(
    [](const auto& value) -> std::string
    {
      using T = std::decay_t<decltype(value)>;

      if constexpr (std::is_same_v<T, std::string>)
      {
        return value;
      }
      else if constexpr (std::is_same_v<T, bool>)
      {
        return value ? "true" : "false";
      }
      else
      {
        std::stringstream stream;

        stream << value;

        return stream.str();
      }
    },
    literal.value);
}

auto literal_is_string(const LiteralNode& literal) -> bool
{
  return std::holds_alternative<std::string>(literal.value) && literal.type == LiteralType::String;
}

auto literal_is_integer(const LiteralNode& literal) -> bool
{
  return std::holds_alternative<int64_t>(literal.value);
}

auto literal_is_boolean(const LiteralNode& literal) -> bool
{
  return std::holds_alternative<bool>(literal.value);
}

auto literal_as_string(const LiteralNode& literal) -> const std::string&
{
  return std::get<std::string>(literal.value);
}

auto literal_as_integer(const LiteralNode& literal) -> int64_t
{
  return std::get<int64_t>(literal.value);
}

auto literal_as_boolean(const LiteralNode& literal) -> bool
{
  return std::get<bool>(literal.value);
}

} // namespace Melon
