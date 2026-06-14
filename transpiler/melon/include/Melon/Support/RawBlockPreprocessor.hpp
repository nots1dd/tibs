#pragma once

#include <string>
#include <string_view>
#include <vector>

#include <Melon/Diagnostics/Diagnostic.hpp>
#include <Melon/Lexer/SourceLocation.hpp>

namespace Melon
{

struct RawBlockPreprocessResult
{
  std::string             processed;
  std::vector<Diagnostic> diagnostics;
};

//
// Transform the verbatim contents of a `raw { ... }` block by consuming
// `@`-prefixed directives that appear on their own line:
//
//   @WS:N                 strip leading whitespace on every following code
//                         line and prepend N spaces. Sticky: stays in effect
//                         until another @WS:N replaces it, or @WS:off clears
//                         it. A subsequent @WS that supersedes an unused one
//                         (no code line in between) is reported as a warning.
//   @WS:off               clear any active @WS state; following lines emit
//                         verbatim.
//   @FORMAT:on|off        replaced with `# cmake-format: on|off`
//   @LINT:disable RULE    replaced with `# cmake-lint: disable=RULE`
//
// `block_start` is the source location of the '{' opening the raw block, so
// diagnostics can point at accurate (line, column) inside the original file.
//
auto preprocess_raw_block(std::string_view source, SourceLocation block_start)
  -> RawBlockPreprocessResult;

} // namespace Melon
