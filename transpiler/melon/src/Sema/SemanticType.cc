#include <Melon/Sema/SemanticType.hpp>

namespace Melon
{

auto semantic_type_name(SemanticType type) -> std::string_view
{
  switch (type)
  {
    case SemanticType::Invalid:
      return "invalid";

    case SemanticType::String:
      return "string";

    case SemanticType::Boolean:
      return "boolean";

    case SemanticType::Number:
      return "number";

    case SemanticType::Identifier:
      return "identifier";

    case SemanticType::Any:
      return "any";

    case SemanticType::Array:
      return "array";
  }

  return "unknown";
}

} // namespace Melon
