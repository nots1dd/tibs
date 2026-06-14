#include <Melon/Support/RawBlockPreprocessor.hpp>

#include <array>
#include <cctype>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include <Melon/Diagnostics/DiagnosticBuilder.hpp>
#include <Melon/Support/SuggestionEngine.hpp>

namespace Melon
{

namespace
{

auto is_inline_whitespace(char c) -> bool { return c == ' ' || c == '\t'; }

auto ltrim_inline(std::string_view s) -> std::string_view
{
  size_t i = 0;
  while (i < s.size() && is_inline_whitespace(s[i]))
  {
    ++i;
  }
  return s.substr(i);
}

auto rtrim_inline(std::string_view s) -> std::string_view
{
  size_t end = s.size();
  while (end > 0 && is_inline_whitespace(s[end - 1]))
  {
    --end;
  }
  return s.substr(0, end);
}

auto trim_inline(std::string_view s) -> std::string_view
{
  return rtrim_inline(ltrim_inline(s));
}

//
// known raw-block directive names. Kept in one place so the suggestion engine
// for UnknownRawDirective and any future directive-introspection share a
// single source of truth.
//

auto known_directives() -> std::span<const std::string_view>
{
  static constexpr std::array<std::string_view, 3> names{"WS", "FORMAT", "LINT"};

  return names;
}

struct ParsedDirective
{
  std::string_view name;
  std::string_view args;
  bool             has_colon = false;
  size_t           at_offset = 0; // column offset of '@' within the line
};

//
// returns std::nullopt if `line` is not a directive line
// (i.e. does not start with optional whitespace followed by '@')
//
// otherwise extracts name (alpha-uppercase only) and trimmed args.
// `name` may be empty if the directive is malformed (e.g. "@:foo");
// callers should treat empty name as malformed.
//
auto try_parse_directive_line(std::string_view line) -> std::optional<ParsedDirective>
{
  size_t i = 0;
  while (i < line.size() && is_inline_whitespace(line[i]))
  {
    ++i;
  }

  if (i >= line.size() || line[i] != '@')
  {
    return std::nullopt;
  }

  ParsedDirective directive;
  directive.at_offset = i;

  ++i; // consume '@'

  size_t name_begin = i;
  while (i < line.size() && std::isupper(static_cast<unsigned char>(line[i])))
  {
    ++i;
  }
  directive.name = line.substr(name_begin, i - name_begin);

  if (i < line.size() && line[i] == ':')
  {
    directive.has_colon = true;
    ++i;
    directive.args = trim_inline(line.substr(i));
  }
  else
  {
    directive.args = trim_inline(line.substr(i));
  }

  return directive;
}

auto parse_unsigned_int(std::string_view s, size_t& out) -> bool
{
  if (s.empty())
  {
    return false;
  }
  size_t value = 0;
  for (char c : s)
  {
    if (!std::isdigit(static_cast<unsigned char>(c)))
    {
      return false;
    }
    value = value * 10 + static_cast<size_t>(c - '0');
  }
  out = value;
  return true;
}

//
// split args around whitespace into at most two tokens.
// returns true if exactly two non-empty tokens were extracted.
//
auto split_two_tokens(std::string_view s, std::string_view& first, std::string_view& second) -> bool
{
  size_t i = 0;
  while (i < s.size() && is_inline_whitespace(s[i]))
  {
    ++i;
  }
  size_t first_begin = i;
  while (i < s.size() && !is_inline_whitespace(s[i]))
  {
    ++i;
  }
  size_t first_end = i;
  while (i < s.size() && is_inline_whitespace(s[i]))
  {
    ++i;
  }
  size_t second_begin = i;
  while (i < s.size() && !is_inline_whitespace(s[i]))
  {
    ++i;
  }
  size_t second_end = i;
  while (i < s.size() && is_inline_whitespace(s[i]))
  {
    ++i;
  }

  if (i != s.size() || first_begin == first_end || second_begin == second_end)
  {
    return false;
  }

  first  = s.substr(first_begin, first_end - first_begin);
  second = s.substr(second_begin, second_end - second_begin);
  return true;
}

} // namespace

auto preprocess_raw_block(std::string_view source, SourceLocation block_start)
  -> RawBlockPreprocessResult
{
  RawBlockPreprocessResult result;
  result.processed.reserve(source.size());

  //
  // first character of the lexeme sits immediately after '{'
  //
  size_t current_line   = block_start.line;
  size_t current_column = block_start.column + 1;
  size_t current_index  = block_start.index + 1;

  //
  // active_ws is the currently-sticky indent (nullopt = passthrough).
  // pending_ws_span tracks the *most recent* @WS directive that has not yet
  // had a chance to apply to a code line. it is cleared when a code line is
  // emitted with the active indent, and re-set when a fresh @WS is seen.
  // a pending directive that is replaced by another @WS (or @WS:off), or
  // left hanging at end-of-block, yields an "unused directive" warning.
  //
  std::optional<size_t>     active_ws;
  std::optional<SourceSpan> pending_ws_span;

  size_t pos = 0;
  while (pos < source.size())
  {
    //
    // slice the next line (without its terminating newline)
    //
    size_t line_begin = pos;
    while (pos < source.size() && source[pos] != '\n')
    {
      ++pos;
    }
    std::string_view line       = source.substr(line_begin, pos - line_begin);
    bool             has_newline = (pos < source.size());

    //
    // source span for the entire line content (excluding the newline)
    //
    SourceLocation line_end_loc{.index  = current_index + line.size(),
                                .line   = current_line,
                                .column = current_column + line.size()};

    auto directive = try_parse_directive_line(line);

    if (directive.has_value())
    {
      SourceLocation at_loc{.index  = current_index + directive->at_offset,
                            .line   = current_line,
                            .column = current_column + directive->at_offset};
      SourceSpan     directive_span{.begin = at_loc, .end = line_end_loc};

      const std::string_view name = directive->name;

      if (name.empty())
      {
        result.diagnostics.push_back(
          DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::UnknownRawDirective)
            .primary(directive_span, "expected directive name after '@'")
            .help("directive names use uppercase letters, e.g. '@WS:2'")
            .build());

        result.processed.append(line);
      }
      else if (name == "WS")
      {
        bool   is_off = directive->has_colon && directive->args == "off";
        size_t value  = 0;
        bool   valid_int =
          directive->has_colon && !is_off && parse_unsigned_int(directive->args, value);

        if (!is_off && !valid_int)
        {
          result.diagnostics.push_back(
            DiagnosticBuilder(DiagnosticSeverity::Error,
                              DiagnosticCode::InvalidRawDirectiveArgument)
              .primary(directive_span, "@WS requires a non-negative integer argument or 'off'")
              .help("use '@WS:N' to set sticky indent, or '@WS:off' to clear it")
              .build());

          result.processed.append(line);
        }
        else
        {
          if (pending_ws_span.has_value())
          {
            result.diagnostics.push_back(
              DiagnosticBuilder(DiagnosticSeverity::Warning, DiagnosticCode::UnusedRawDirective)
                .primary(*pending_ws_span, "previous @WS directive had no effect")
                .secondary(directive_span, "superseded by this directive")
                .build());
          }

          if (is_off)
          {
            active_ws.reset();
            pending_ws_span.reset();
          }
          else
          {
            active_ws       = value;
            pending_ws_span = directive_span;
          }

          //
          // directive line is dropped entirely (no output, swallow newline)
          //
          if (has_newline)
          {
            ++pos;
            ++current_line;
            current_column = 1;
            current_index += line.size() + 1;
          }
          else
          {
            current_index += line.size();
            current_column += line.size();
          }
          continue;
        }
      }
      else if (name == "FORMAT")
      {
        if (!directive->has_colon ||
            (directive->args != "on" && directive->args != "off"))
        {
          result.diagnostics.push_back(
            DiagnosticBuilder(DiagnosticSeverity::Error,
                              DiagnosticCode::InvalidRawDirectiveArgument)
              .primary(directive_span, "@FORMAT requires 'on' or 'off'")
              .help("use '@FORMAT:on' or '@FORMAT:off'")
              .build());

          result.processed.append(line);
        }
        else
        {
          result.processed.append("# cmake-format: ");
          result.processed.append(directive->args);
        }
      }
      else if (name == "LINT")
      {
        std::string_view verb;
        std::string_view rule;
        bool             ok = directive->has_colon && split_two_tokens(directive->args, verb, rule);
        if (!ok || verb != "disable")
        {
          result.diagnostics.push_back(
            DiagnosticBuilder(DiagnosticSeverity::Error,
                              DiagnosticCode::InvalidRawDirectiveArgument)
              .primary(directive_span, "@LINT requires 'disable <rule-id>'")
              .help("use '@LINT:disable rule-id' to suppress a single lint rule")
              .build());

          result.processed.append(line);
        }
        else
        {
          result.processed.append("# cmake-lint: disable=");
          result.processed.append(rule);
        }
      }
      else
      {
        auto builder =
          DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::UnknownRawDirective)
            .primary(directive_span,
                     "unknown raw-block directive '@" + std::string(name) + "'");

        //
        // prefer the typo suggestion as the actionable help line and keep the
        // supported-directives summary as a note so both pieces of context
        // survive (help is single-valued; notes accumulate).
        //

        if (auto suggestion = nearest_string(name, known_directives()))
        {
          builder.help("did you mean '@" + std::string(*suggestion) + "'?");

          builder.note("supported directives: @WS:N, @FORMAT:on|off, @LINT:disable RULE");
        }
        else
        {
          builder.help("supported: @WS:N, @FORMAT:on|off, @LINT:disable RULE");
        }

        result.diagnostics.push_back(builder.build());

        result.processed.append(line);
      }
    }
    else
    {
      //
      // plain code line
      //
      bool is_blank = true;
      for (char c : line)
      {
        if (!is_inline_whitespace(c))
        {
          is_blank = false;
          break;
        }
      }

      if (active_ws.has_value() && !is_blank)
      {
        result.processed.append(*active_ws, ' ');
        std::string_view stripped = ltrim_inline(line);
        result.processed.append(stripped);
        pending_ws_span.reset();
      }
      else
      {
        result.processed.append(line);
      }
    }

    if (has_newline)
    {
      result.processed.push_back('\n');
      ++pos;
      ++current_line;
      current_column = 1;
      current_index += line.size() + 1;
    }
    else
    {
      current_index += line.size();
      current_column += line.size();
    }
  }

  if (pending_ws_span.has_value())
  {
    result.diagnostics.push_back(
      DiagnosticBuilder(DiagnosticSeverity::Warning, DiagnosticCode::UnusedRawDirective)
        .primary(*pending_ws_span, "@WS directive has no following code line")
        .build());
  }

  return result;
}

} // namespace Melon
