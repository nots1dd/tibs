#include <Melon/AST/BinaryOpNode.hpp>
#include <Melon/AST/UnaryOpNode.hpp>

namespace Melon
{

auto unary_operator_name(UnaryOperator op) -> const char*
{
  switch (op)
  {
    case UnaryOperator::Not:
      return "not";
  }

  return "?";
}

auto binary_operator_name(BinaryOperator op) -> const char*
{
  switch (op)
  {
    case BinaryOperator::Less:
      return "<";
    case BinaryOperator::Greater:
      return ">";
    case BinaryOperator::LessEqual:
      return "<=";
    case BinaryOperator::GreaterEqual:
      return ">=";
    case BinaryOperator::Equal:
      return "==";
    case BinaryOperator::NotEqual:
      return "!=";
    case BinaryOperator::LogicalAnd:
      return "and";
    case BinaryOperator::LogicalOr:
      return "or";
    case BinaryOperator::Concat:
      return "+";
  }

  return "?";
}

} // namespace Melon
