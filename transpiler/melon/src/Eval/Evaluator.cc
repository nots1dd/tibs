#include <Melon/Eval/Evaluator.hpp>

#include <charconv>
#include <system_error>

#include <Melon/AST/ArrayNode.hpp>
#include <Melon/AST/AttributeNode.hpp>
#include <Melon/AST/BinaryOpNode.hpp>
#include <Melon/AST/CheckNode.hpp>
#include <Melon/AST/IdentifierNode.hpp>
#include <Melon/AST/InterpolatedStringNode.hpp>
#include <Melon/AST/LiteralNode.hpp>
#include <Melon/AST/UnaryOpNode.hpp>
#include <Melon/Diagnostics/DiagnosticBuilder.hpp>

namespace Melon
{

Evaluator::Evaluator(ConfigContext& config, std::vector<Diagnostic>& diagnostics)

    : m_config(config), m_diagnostics(diagnostics)
{
}

void Evaluator::set_local_values(const std::unordered_map<std::string, Value>* values)
{
  m_local_values = values;
}

auto Evaluator::emit(DiagnosticCode code, DiagnosticSeverity severity, SourceSpan span,
                     const std::string& message, const std::string& help) -> void
{
  auto builder = DiagnosticBuilder(severity, code).primary(span, message);

  if (!help.empty())
  {
    builder.help(help);
  }

  m_diagnostics.push_back(builder.build());
}

auto Evaluator::eval(ExpressionNode* expression) -> std::optional<Value>
{
  if (!expression)
  {
    return std::nullopt;
  }

  if (auto* literal = dynamic_cast<LiteralNode*>(expression))
  {
    if (const auto* boolean = std::get_if<bool>(&literal->value))
    {
      return Value{*boolean};
    }

    if (const auto* number = std::get_if<std::int64_t>(&literal->value))
    {
      return Value{*number};
    }

    return Value{std::get<std::string>(literal->value)};
  }

  if (auto* interpolated = dynamic_cast<InterpolatedStringNode*>(expression))
  {
    return eval_interpolated_string(*interpolated);
  }

  if (auto* identifier = dynamic_cast<IdentifierNode*>(expression))
  {
    if (m_local_values)
    {
      if (const auto found = m_local_values->find(std::string(identifier->name.view()));
          found != m_local_values->end())
      {
        return found->second;
      }
    }

    //
    // no symbol at all means BindingPass already emitted S002; stay quiet so
    // the same typo does not produce two errors.
    //

    if (!identifier->symbol)
    {
      return std::nullopt;
    }

    if (const auto* value = m_config.lookup(std::string(identifier->name.view())))
    {
      return *value;
    }

    emit(DiagnosticCode::ValueNotYetDeclared, DiagnosticSeverity::Error, identifier->span,
         "'" + std::string(identifier->name.view()) + "' is used before its declaration",
         "options and variables evaluate in order; move the use below the declaration");

    return std::nullopt;
  }

  if (auto* attribute = dynamic_cast<AttributeNode*>(expression))
  {
    return eval_attribute(*attribute);
  }

  if (auto* check = dynamic_cast<CheckNode*>(expression))
  {
    return eval_check(*check);
  }

  if (auto* array = dynamic_cast<ArrayNode*>(expression))
  {
    if (auto elements = eval_string_array(array))
    {
      return Value{*std::move(elements)};
    }

    return std::nullopt;
  }

  if (auto* unary = dynamic_cast<UnaryOpNode*>(expression))
  {
    auto operand = eval(unary->operand);

    if (!operand)
    {
      return std::nullopt;
    }

    if (const auto* boolean = std::get_if<bool>(&*operand))
    {
      return Value{!*boolean};
    }

    emit(DiagnosticCode::InvalidExpressionType, DiagnosticSeverity::Error, unary->operand->span,
         "'not' requires a boolean operand, got " +
           std::string(value_type_name(*operand)),
         "use an explicit comparison, e.g. x == \"\"");

    return std::nullopt;
  }

  if (auto* binary = dynamic_cast<BinaryOpNode*>(expression))
  {
    auto left = eval(binary->left);

    if (!left)
    {
      return std::nullopt;
    }

    auto right = eval(binary->right);

    if (!right)
    {
      return std::nullopt;
    }

    switch (binary->op)
    {
      case BinaryOperator::LogicalAnd:
      case BinaryOperator::LogicalOr:
      {
        const auto* a = std::get_if<bool>(&*left);
        const auto* b = std::get_if<bool>(&*right);

        if (!a || !b)
        {
          emit(DiagnosticCode::InvalidExpressionType, DiagnosticSeverity::Error, binary->span,
               "logical operators require boolean operands",
               "comparisons and options are boolean; use explicit comparisons for strings");

          return std::nullopt;
        }

        return Value{binary->op == BinaryOperator::LogicalAnd ? (*a && *b) : (*a || *b)};
      }

      case BinaryOperator::Equal:
      case BinaryOperator::NotEqual:
      {
        auto equal = value_equals(*left, *right);

        if (!equal)
        {
          emit(DiagnosticCode::ComparisonTypeMismatch, DiagnosticSeverity::Error, binary->span,
               "cannot compare " + std::string(value_type_name(*left)) + " with " +
                 std::string(value_type_name(*right)),
               "both sides of == / != must share a type");

          return std::nullopt;
        }

        return Value{binary->op == BinaryOperator::Equal ? *equal : !*equal};
      }

      case BinaryOperator::Less:
      case BinaryOperator::Greater:
      case BinaryOperator::LessEqual:
      case BinaryOperator::GreaterEqual:
      {
        auto ordering = value_compare(*left, *right);

        if (!ordering)
        {
          emit(DiagnosticCode::ComparisonTypeMismatch, DiagnosticSeverity::Error, binary->span,
               "cannot order " + std::string(value_type_name(*left)) + " against " +
                 std::string(value_type_name(*right)),
               "< > <= >= work on numbers and version strings");

          return std::nullopt;
        }

        switch (binary->op)
        {
          case BinaryOperator::Less:
            return Value{*ordering < 0};
          case BinaryOperator::Greater:
            return Value{*ordering > 0};
          case BinaryOperator::LessEqual:
            return Value{*ordering <= 0};
          default:
            return Value{*ordering >= 0};
        }
      }

      case BinaryOperator::Concat:
      {
        const auto* a_string = std::get_if<std::string>(&*left);
        const auto* b_string = std::get_if<std::string>(&*right);

        if (a_string && b_string)
        {
          return Value{*a_string + *b_string};
        }

        auto* a_array = std::get_if<std::vector<std::string>>(&*left);
        auto* b_array = std::get_if<std::vector<std::string>>(&*right);

        if (a_array && b_array)
        {
          auto combined = *a_array;

          combined.insert(combined.end(), b_array->begin(), b_array->end());

          return Value{std::move(combined)};
        }

        emit(DiagnosticCode::InvalidConcatOperands, DiagnosticSeverity::Error, binary->span,
             "'+' requires two strings or two arrays",
             "got " + std::string(value_type_name(*left)) + " + " +
               std::string(value_type_name(*right)));

        return std::nullopt;
      }
    }
  }

  return std::nullopt;
}

auto Evaluator::eval_condition(ExpressionNode* expression) -> std::optional<bool>
{
  auto value = eval(expression);

  if (!value)
  {
    return std::nullopt;
  }

  return value_truthy(*value);
}

auto Evaluator::eval_string(ExpressionNode* expression) -> std::optional<std::string>
{
  auto value = eval(expression);

  if (!value)
  {
    return std::nullopt;
  }

  return value_render(*value);
}

auto Evaluator::eval_string_array(ArrayNode* array) -> std::optional<std::vector<std::string>>
{
  if (!array)
  {
    return std::nullopt;
  }

  std::vector<std::string> result;

  for (auto* element : array->elements)
  {
    auto value = eval(element);

    if (!value)
    {
      return std::nullopt;
    }

    if (std::holds_alternative<std::vector<std::string>>(*value))
    {
      //
      // splice array-valued elements (a generate block's outputs, a variable
      // holding a list) into the result.
      //

      const auto& inner = std::get<std::vector<std::string>>(*value);

      result.insert(result.end(), inner.begin(), inner.end());

      continue;
    }

    result.push_back(value_render(*value));
  }

  return result;
}

auto Evaluator::eval_attribute(AttributeNode& attribute) -> std::optional<Value>
{
  const auto base = std::string(attribute.parts[0].view());

  if (attribute.parts.size() == 2)
  {
    const auto property = attribute.parts[1].view();

    if (base == "host")
    {
      return Value{property == "os" ? m_config.host_os : m_config.host_arch};
    }

    if (base == "compiler")
    {
      return Value{property == "id" ? m_config.probes().compiler_id()
                                    : m_config.probes().compiler_version()};
    }

    if (base == "project")
    {
      return Value{property == "name" ? m_config.project_name : m_config.project_version};
    }

    if (property == "found")
    {
      if (auto found = m_config.dependency_found(base))
      {
        return Value{*found};
      }

      if (!attribute.base_symbol)
      {
        return std::nullopt;
      }

      emit(DiagnosticCode::ValueNotYetDeclared, DiagnosticSeverity::Error, attribute.span,
           "dependency '" + base + "' is used before its declaration is evaluated",
           "move the attribute read below the dependency declaration");

      return std::nullopt;
    }

    if (property == "outputs")
    {
      if (const auto* outputs = m_config.generate_outputs(base))
      {
        return Value{*outputs};
      }

      if (!attribute.base_symbol)
      {
        return std::nullopt;
      }

      emit(DiagnosticCode::ValueNotYetDeclared, DiagnosticSeverity::Error, attribute.span,
           "generate block '" + base + "' is used before its declaration is evaluated",
           "move the attribute read below the generate declaration");

      return std::nullopt;
    }
  }

  //
  // BindingPass already emitted S016 for anything else.
  //

  return std::nullopt;
}

auto Evaluator::eval_check(CheckNode& check) -> std::optional<Value>
{
  auto argument = eval_string(check.argument);

  if (!argument)
  {
    return std::nullopt;
  }

  if (!m_config.probes().toolchain_available())
  {
    if (!m_toolchain_warned)
    {
      m_toolchain_warned = true;

      emit(DiagnosticCode::ToolchainUnavailable, DiagnosticSeverity::Warning, check.span,
           "no usable compiler found; check probes evaluate to false",
           "pass --compiler <name-or-path> or set $CXX");
    }

    return Value{false};
  }

  const auto kind = check.check_kind.view();

  if (kind == "has_header")
  {
    return Value{m_config.probes().has_header(*argument)};
  }

  if (kind == "has_function")
  {
    return Value{m_config.probes().has_function(*argument)};
  }

  return Value{m_config.probes().has_flag(*argument)};
}

namespace
{

//
// parse an interpolation path: `name`, `a.b`, with an optional trailing
// `[N]` index on the final segment (e.g. `${parser.outputs[0]}`).
//

struct InterpolationPath
{
  std::vector<std::string> parts;

  std::optional<size_t> index;
};

auto parse_interpolation_path(const std::string& text) -> std::optional<InterpolationPath>
{
  InterpolationPath path;

  std::string rest = text;

  //
  // trailing [N]
  //

  if (!rest.empty() && rest.back() == ']')
  {
    const auto open = rest.rfind('[');

    if (open == std::string::npos)
    {
      return std::nullopt;
    }

    const auto digits = rest.substr(open + 1, rest.size() - open - 2);

    size_t index = 0;

    const auto conv = std::from_chars(digits.data(), digits.data() + digits.size(), index);

    if (conv.ec != std::errc{} || conv.ptr != digits.data() + digits.size())
    {
      return std::nullopt;
    }

    path.index = index;

    rest = rest.substr(0, open);
  }

  size_t pos = 0;

  while (pos <= rest.size())
  {
    const auto dot = rest.find('.', pos);

    auto part = rest.substr(pos, dot == std::string::npos ? dot : dot - pos);

    if (part.empty())
    {
      return std::nullopt;
    }

    path.parts.push_back(std::move(part));

    if (dot == std::string::npos)
    {
      break;
    }

    pos = dot + 1;
  }

  return path;
}

} // namespace

auto Evaluator::resolve_interpolation_path(const std::string& text, SourceSpan span)
  -> std::optional<std::string>
{
  auto path = parse_interpolation_path(text);

  if (!path || path->parts.empty() || path->parts.size() > 2)
  {
    emit(DiagnosticCode::UnresolvedIdentifier, DiagnosticSeverity::Error, span,
         "invalid interpolation '${" + text + "}'",
         "interpolations look like ${name}, ${host.os}, or ${parser.outputs[0]}");

    return std::nullopt;
  }

  std::optional<Value> value;

  if (path->parts.size() == 1)
  {
    const auto& name = path->parts.front();

    value = [&]() -> std::optional<Value>
    {
      if (m_local_values)
      {
        if (const auto found = m_local_values->find(name); found != m_local_values->end())
        {
          return found->second;
        }
      }

      if (const auto* found = m_config.lookup(name))
      {
        return *found;
      }

      return std::nullopt;
    }();

    if (!value)
    {
      emit(DiagnosticCode::UnresolvedIdentifier, DiagnosticSeverity::Error, span,
           "'${" + text + "}' does not name an option or variable",
           "declare it with let/option, or escape a literal $ with \\$");

      return std::nullopt;
    }
  }
  else
  {
    //
    // dotted attribute: host.os / compiler.* / project.* / <dep>.found /
    // <gen>.outputs
    //

    const auto& base     = path->parts[0];
    const auto& property = path->parts[1];

    if (base == "host")
    {
      value = Value{property == "os" ? m_config.host_os : m_config.host_arch};
    }
    else if (base == "compiler")
    {
      value = Value{property == "id" ? m_config.probes().compiler_id()
                                     : m_config.probes().compiler_version()};
    }
    else if (base == "project")
    {
      value = Value{property == "name" ? m_config.project_name : m_config.project_version};
    }
    else if (property == "found")
    {
      if (auto found = m_config.dependency_found(base))
      {
        value = Value{*found};
      }
    }
    else if (property == "outputs")
    {
      if (const auto* outputs = m_config.generate_outputs(base))
      {
        value = Value{*outputs};
      }
    }

    if (!value)
    {
      emit(DiagnosticCode::UnresolvedIdentifier, DiagnosticSeverity::Error, span,
           "'${" + text + "}' could not be resolved",
           "valid forms: ${name}, ${host.os}, ${compiler.id}, ${project.version}, "
           "${<dep>.found}, ${<gen>.outputs}");

      return std::nullopt;
    }
  }

  //
  // index into arrays
  //

  if (path->index)
  {
    auto* array = std::get_if<std::vector<std::string>>(&*value);

    if (!array || *path->index >= array->size())
    {
      emit(DiagnosticCode::InvalidExpressionType, DiagnosticSeverity::Error, span,
           "'${" + text + "}' indexes a value that is not an array or is out of range",
           "indexing requires an array attribute like ${parser.outputs[0]}");

      return std::nullopt;
    }

    return (*array)[*path->index];
  }

  return value_render(*value);
}

auto Evaluator::eval_interpolated_string(InterpolatedStringNode& node) -> std::optional<Value>
{
  std::string result;

  for (const auto& segment : node.segments)
  {
    if (segment.kind == StringSegmentKind::Literal)
    {
      result += segment.text;

      continue;
    }

    auto resolved = resolve_interpolation_path(segment.text, segment.span);

    if (!resolved)
    {
      return std::nullopt;
    }

    result += *resolved;
  }

  return Value{std::move(result)};
}

} // namespace Melon
