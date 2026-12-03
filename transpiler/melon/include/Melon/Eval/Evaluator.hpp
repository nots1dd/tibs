#pragma once

#include <optional>
#include <string>
#include <vector>

#include <Melon/AST/ASTContext.hpp>
#include <Melon/Diagnostics/Diagnostic.hpp>
#include <Melon/Eval/ConfigContext.hpp>
#include <Melon/Eval/Value.hpp>

namespace Melon
{

struct ExpressionNode;
struct InterpolatedStringNode;
struct ArrayNode;

//
// the configure-step expression evaluator. Walks AST expressions against a
// ConfigContext and produces concrete Values. Failures emit diagnostics
// (S002/S014/S015/S019, C001/C004) and return nullopt; callers treat nullopt
// as "skip this construct" so one bad expression does not cascade.
//

class Evaluator
{
public:
  Evaluator(ConfigContext& config, std::vector<Diagnostic>& diagnostics);

  //
  // full evaluation to a Value.
  //

  auto eval(ExpressionNode* expression) -> std::optional<Value>;

  //
  // condition position: evaluates, then applies truthiness to non-boolean
  // results (empty string/array and 0 are false).
  //

  auto eval_condition(ExpressionNode* expression) -> std::optional<bool>;

  //
  // string contexts: evaluates and renders (strings verbatim, scalars to
  // text, arrays space-joined).
  //

  auto eval_string(ExpressionNode* expression) -> std::optional<std::string>;

  //
  // array-of-strings contexts (sources, flags, ...). Elements must evaluate
  // to scalars.
  //

  auto eval_string_array(ArrayNode* array) -> std::optional<std::vector<std::string>>;

  //
  // scoped pseudo-variables used while evaluating a generate block's command
  // string: ${inputs} / ${outputs[N]}. Consulted before the configuration.
  //

  auto set_local_values(const std::unordered_map<std::string, Value>* values) -> void;

private:
  auto eval_attribute(struct AttributeNode& attribute) -> std::optional<Value>;

  auto eval_check(struct CheckNode& check) -> std::optional<Value>;

  auto resolve_interpolation_path(const std::string& text, SourceSpan span)
    -> std::optional<std::string>;

  auto eval_interpolated_string(InterpolatedStringNode& node) -> std::optional<Value>;

  auto emit(DiagnosticCode code, DiagnosticSeverity severity, SourceSpan span,
            const std::string& message, const std::string& help = "") -> void;

  ConfigContext& m_config;

  std::vector<Diagnostic>& m_diagnostics;

  const std::unordered_map<std::string, Value>* m_local_values = nullptr;

  bool m_toolchain_warned = false;
};

} // namespace Melon
