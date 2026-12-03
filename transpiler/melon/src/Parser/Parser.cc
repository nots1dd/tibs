#include <algorithm>
#include <cctype>
#include <charconv>
#include <cstdint>
#include <system_error>

#include <Melon/AST/IdentifierNode.hpp>
#include <Melon/Diagnostics/DiagnosticBuilder.hpp>
#include <Melon/Parser/Parser.hpp>
#include <Melon/Parser/ParserUtils.hpp>

#define CHECK_FOR_PANIC() \
  if (m_panic_mode)       \
  {                       \
    return nullptr;       \
  }

namespace Melon
{

namespace
{

auto is_expression_start(TokenType type) -> bool
{
  switch (type)
  {
    case TokenType::Identifier:
    case TokenType::String:
    case TokenType::Number:
    case TokenType::KeywordTrue:
    case TokenType::KeywordFalse:
    case TokenType::KeywordCheck:
    case TokenType::LBracket:
      return true;

    default:
      return false;
  }
}

//
// strip the common leading indentation shared by all non-empty lines of a
// raw block body. v2 has no @-directives; dedenting is the entire
// preprocessing step, so `raw cmake { ... }` reads naturally at any nesting
// depth in the source while emitting flush-left backend code.
//

auto dedent_block(const std::string& text) -> std::string
{
  std::vector<std::string> lines;

  std::string current;

  for (char c : text)
  {
    if (c == '\n')
    {
      lines.push_back(std::move(current));
      current.clear();
    }
    else
    {
      current += c;
    }
  }

  lines.push_back(std::move(current));

  size_t min_indent = std::string::npos;

  for (const auto& line : lines)
  {
    const auto first = line.find_first_not_of(" \t");

    if (first == std::string::npos)
    {
      continue;
    }

    min_indent = std::min(min_indent, first);
  }

  if (min_indent == std::string::npos || min_indent == 0)
  {
    return text;
  }

  std::string result;

  for (auto& line : lines)
  {
    if (line.find_first_not_of(" \t") == std::string::npos)
    {
      //
      // whitespace-only lines emit empty
      //

      result += '\n';

      continue;
    }

    result.append(line, min_indent, std::string::npos);

    result += '\n';
  }

  //
  // preserve the input's trailing-newline shape: the loop above appends '\n'
  // after every line including the last (possibly empty) one, so drop the
  // extra terminator when the source block did not end with a newline.
  //

  if (!text.empty() && text.back() != '\n' && !result.empty() && result.back() == '\n')
  {
    result.pop_back();
  }

  return result;
}

//
// normalize a package name into a symbol identifier: lowercase, with any
// non-identifier byte mapped to '_'. `dependency "Boost"` binds `boost`.
//

auto normalize_symbol_name(const std::string& package) -> std::string
{
  std::string name;

  name.reserve(package.size());

  for (char c : package)
  {
    const auto u = static_cast<unsigned char>(c);

    if (std::isalnum(u) || c == '_')
    {
      name += static_cast<char>(std::tolower(u));
    }
    else
    {
      name += '_';
    }
  }

  return name;
}

} // namespace

Parser::Parser(ASTContext& context, std::vector<Token> tokens)

    : m_context(context), m_tokens(std::move(tokens))
{
}

auto Parser::parse() -> TranslationUnit
{
  TranslationUnit unit;

  while (!is_at_end())
  {
    if (m_panic_mode)
    {
      synchronize();
    }

    size_t before = m_current;

    auto* statement = parse_statement();

    if (statement)
    {
      unit.statements.push_back(statement);
    }

    //
    // infinite loop protection
    //

    if (m_current == before)
    {
      advance();
    }
  }

  return unit;
}

void Parser::emit(Diagnostic diagnostic)
{
  //
  // suppress cascaded diagnostics
  //

  if (m_panic_mode)
  {
    return;
  }

  m_panic_mode = true;

  m_diagnostics.push_back(std::move(diagnostic));
}

auto Parser::diagnostics() const -> const std::vector<Diagnostic>& { return m_diagnostics; }

auto Parser::parse_identifier_expression() -> ExpressionNode*
{
  CHECK_FOR_PANIC();

  if (!check(TokenType::Identifier))
  {
    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedIdentifier)
           .primary(peek().span, "expected identifier here")
           .build());

    return nullptr;
  }

  const auto& first = advance();

  //
  // dotted attribute read: host.os, compiler.version, <dep>.found, ...
  //

  if (check(TokenType::Dot))
  {
    auto* node = m_context.make<AttributeNode>();

    node->parts.push_back(m_context.intern(first.lexeme));

    node->span.begin = first.span.begin;

    while (match(TokenType::Dot))
    {
      if (!check(TokenType::Identifier))
      {
        emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedIdentifier)
               .primary(peek().span, "expected identifier after '.'")
               .help("attributes are dotted reads like host.os or compiler.id")
               .build());

        return node;
      }

      const auto& segment = advance();

      node->parts.push_back(m_context.intern(segment.lexeme));

      node->span.end = segment.span.end;
    }

    return node;
  }

  auto* node = m_context.make<IdentifierNode>();

  node->name = m_context.intern(first.lexeme);

  node->span = first.span;

  return node;
}

auto Parser::parse_statement() -> StatementNode*
{
  CHECK_FOR_PANIC();

  if (check(TokenType::KeywordProject))
  {
    return parse_project();
  }

  if (check(TokenType::KeywordExecutable) || check(TokenType::KeywordStaticLibrary) ||
      check(TokenType::KeywordSharedLibrary) || check(TokenType::KeywordInterface))
  {
    return parse_target();
  }

  if (check(TokenType::KeywordRaw))
  {
    return parse_native_block();
  }

  if (check(TokenType::KeywordOption))
  {
    return parse_option();
  }

  if (check(TokenType::KeywordLet))
  {
    return parse_variable();
  }

  if (check(TokenType::KeywordMessage))
  {
    return parse_message();
  }

  if (check(TokenType::KeywordIf))
  {
    return parse_conditional();
  }

  if (check(TokenType::KeywordDependency))
  {
    return parse_dependency();
  }

  if (check(TokenType::KeywordGenerate))
  {
    return parse_generate();
  }

  if (check(TokenType::KeywordTest))
  {
    return parse_test();
  }

  if (check(TokenType::KeywordSubdir))
  {
    return parse_subdir();
  }

  if (check(TokenType::KeywordInstallHeaders))
  {
    return parse_install_headers();
  }

  if (check(TokenType::KeywordInstallData))
  {
    return parse_install_data();
  }

  if (check(TokenType::Identifier))
  {
    return parse_property();
  }

  emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::UnexpectedToken)
         .primary(peek().span, "unexpected token '" + token_to_debug_string(peek()) + "'")
         .help("remove the token or place it inside a valid declaration")
         .build());

  synchronize();

  return nullptr;
}

auto Parser::parse_native_block() -> NativeBlockNode*
{
  CHECK_FOR_PANIC();

  const auto& keyword = advance();

  auto* node = m_context.make<NativeBlockNode>();

  if (check(TokenType::Identifier))
  {
    const auto& tag = advance();

    node->backend_tag = m_context.intern(tag.lexeme);
  }

  if (!check(TokenType::RawBlock))
  {
    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedOpeningBrace)
           .primary(peek().span, "expected raw block here")
           .secondary(keyword.span, "raw statement starts here")
           .help("write native build-system code inside 'raw <backend> { ... }'")
           .build());

    synchronize();

    return nullptr;
  }

  const auto& block = advance();

  if (node->backend_tag.empty())
  {
    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedBackendTag)
           .primary(keyword.span, "raw block is missing its backend tag")
           .help("write 'raw cmake { ... }' or 'raw ninja { ... }'; untagged v1 raw blocks "
                 "are not portable")
           .build());
  }

  node->code = dedent_block(block.lexeme);

  node->span = {.begin = keyword.span.begin, .end = block.span.end};

  return node;
}

auto Parser::parse_option() -> OptionNode*
{
  CHECK_FOR_PANIC();

  const auto& keyword = advance();

  if (!check(TokenType::Identifier))
  {
    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedIdentifier)
           .primary(peek().span, "expected option name here")
           .secondary(keyword.span, "option declaration starts here")
           .help("provide an option identifier")
           .build());

    synchronize();

    return nullptr;
  }

  const auto& name = advance();

  auto* node = m_context.make<OptionNode>();

  node->name = m_context.intern(name.lexeme);

  //
  // mandatory type annotation: `option x : bool = true`
  //

  if (!match(TokenType::Colon))
  {
    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedOptionType)
           .primary(peek().span, "expected ': <type>' here")
           .secondary(name.span, "option declared here")
           .help("option declarations are typed: option " + name.lexeme +
                 " : bool|int|string|choice [...] = <default>")
           .build());

    synchronize();

    return nullptr;
  }

  if (!check(TokenType::Identifier))
  {
    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedOptionType)
           .primary(peek().span, "expected option type here")
           .help("valid types: bool, int, string, choice [ \"a\", \"b\" ]")
           .build());

    synchronize();

    return nullptr;
  }

  const auto& type = advance();

  if (type.lexeme == "bool")
  {
    node->option_type = OptionType::Bool;
  }
  else if (type.lexeme == "int")
  {
    node->option_type = OptionType::Int;
  }
  else if (type.lexeme == "string")
  {
    node->option_type = OptionType::String;
  }
  else if (type.lexeme == "choice")
  {
    node->option_type = OptionType::Choice;

    if (!parse_string_literal_array(node->choices))
    {
      synchronize();

      return nullptr;
    }
  }
  else
  {
    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedOptionType)
           .primary(type.span, "unknown option type '" + type.lexeme + "'")
           .help("valid types: bool, int, string, choice [ \"a\", \"b\" ]")
           .build());

    synchronize();

    return nullptr;
  }

  if (!match(TokenType::Equal))
  {
    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedExpression)
           .primary(peek().span, "expected '=' followed by the default value here")
           .secondary(name.span, "option declared here")
           .build());

    synchronize();

    return nullptr;
  }

  node->default_value = parse_expression();

  if (!node->default_value)
  {
    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedExpression)
           .primary(peek().span, "expected option default value here")
           .secondary(name.span, "option declared here")
           .help("provide a default value matching the option type")
           .build());

    synchronize();

    return nullptr;
  }

  if (check(TokenType::String))
  {
    const auto& description = advance();

    node->description = description.lexeme;
    node->span        = {.begin = keyword.span.begin, .end = description.span.end};

    return node;
  }

  node->span = {.begin = keyword.span.begin, .end = node->default_value->span.end};

  return node;
}

auto Parser::parse_variable() -> VariableNode*
{
  CHECK_FOR_PANIC();

  const auto& keyword = advance();

  if (!check(TokenType::Identifier))
  {
    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedIdentifier)
           .primary(peek().span, "expected variable name here")
           .secondary(keyword.span, "variable declaration starts here")
           .help("provide a variable identifier")
           .build());

    synchronize();

    return nullptr;
  }

  const auto& name = advance();

  if (match(TokenType::Equal))
  {
    // optional readability separator
  }

  auto* node = m_context.make<VariableNode>();

  node->name  = m_context.intern(name.lexeme);
  node->value = parse_expression();

  if (!node->value)
  {
    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedExpression)
           .primary(peek().span, "expected variable value here")
           .secondary(name.span, "variable declared here")
           .help("provide a literal, identifier, or concatenation value")
           .build());

    synchronize();

    return nullptr;
  }

  node->span = {.begin = keyword.span.begin, .end = node->value->span.end};

  return node;
}

auto Parser::parse_message() -> MessageNode*
{
  CHECK_FOR_PANIC();

  const auto& keyword = advance();

  auto* node = m_context.make<MessageNode>();

  node->value = parse_expression();

  if (!node->value)
  {
    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedExpression)
           .primary(peek().span, "expected message value here")
           .secondary(keyword.span, "message statement starts here")
           .help("provide a string or identifier message value")
           .build());

    synchronize();

    return nullptr;
  }

  node->span = {.begin = keyword.span.begin, .end = node->value->span.end};

  return node;
}

auto Parser::parse_conditional() -> ConditionalNode*
{
  CHECK_FOR_PANIC();

  const auto& keyword = advance();

  auto* node = m_context.make<ConditionalNode>();

  node->condition = parse_expression();

  if (!node->condition)
  {
    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedExpression)
           .primary(peek().span, "expected condition expression here")
           .secondary(keyword.span, "conditional starts here")
           .help("provide a boolean, option, or check expression")
           .build());

    synchronize();

    return nullptr;
  }

  if (!match(TokenType::LBrace))
  {
    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedOpeningBrace)
           .primary(peek().span, "expected '{' here")
           .secondary(node->condition->span, "condition declared here")
           .help("add '{' to begin conditional block")
           .build());

    synchronize();

    return nullptr;
  }

  node->then_statements = parse_block();

  if (match(TokenType::KeywordElse))
  {
    if (!match(TokenType::LBrace))
    {
      emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedOpeningBrace)
             .primary(peek().span, "expected '{' here")
             .secondary(previous().span, "else branch starts here")
             .help("add '{' to begin else block")
             .build());

      synchronize();

      return nullptr;
    }

    node->else_statements = parse_block();
  }

  node->span = {.begin = keyword.span.begin, .end = previous().span.end};

  return node;
}

//
// parse_string_literal_array: `[ "a", "b" ]` with string literals only.
// Used by dependency bodies (components, links) and choice option types.
// Returns false after emitting a diagnostic.
//

auto Parser::parse_string_literal_array(std::vector<std::string>& out) -> bool
{
  if (!match(TokenType::LBracket))
  {
    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedOpeningBracket)
           .primary(peek().span, "expected '[' here")
           .help("provide an array of quoted strings")
           .build());

    return false;
  }

  while (!check(TokenType::RBracket) && !is_at_end())
  {
    if (!check(TokenType::String))
    {
      emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedLiteral)
             .primary(peek().span, "expected a quoted string here")
             .help("this array accepts string literals only")
             .build());

      return false;
    }

    const auto& value = advance();

    out.push_back(value.lexeme);

    if (!match(TokenType::Comma))
    {
      break;
    }
  }

  if (!match(TokenType::RBracket))
  {
    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedClosingBracket)
           .primary(peek().span, "expected ']' here")
           .help("close the array using ']'")
           .build());

    return false;
  }

  return true;
}

auto Parser::parse_fetch_body(FetchSpec& spec) -> bool
{
  if (!match(TokenType::LBrace))
  {
    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedOpeningBrace)
           .primary(peek().span, "expected '{' here")
           .help("fetch bodies look like: fetch { git \"...\" tag \"...\" }")
           .build());

    return false;
  }

  bool ok = true;

  while (!check(TokenType::RBrace) && !is_at_end())
  {
    if (!check(TokenType::Identifier))
    {
      emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedPropertyName)
             .primary(peek().span, "expected fetch key here")
             .help("valid fetch keys: git, url, tag, hash")
             .build());

      return false;
    }

    const auto& key = advance();

    if (!check(TokenType::String))
    {
      emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedLiteral)
             .primary(peek().span, "expected a quoted string here")
             .secondary(key.span, "fetch key declared here")
             .help("fetch values are quoted strings")
             .build());

      return false;
    }

    const auto& value = advance();

    if (key.lexeme == "git")
    {
      spec.git = value.lexeme;
    }
    else if (key.lexeme == "url")
    {
      spec.url = value.lexeme;
    }
    else if (key.lexeme == "tag")
    {
      spec.tag = value.lexeme;
    }
    else if (key.lexeme == "hash")
    {
      spec.hash = value.lexeme;
    }
    else
    {
      emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::UnknownBlockKey)
             .primary(key.span, "unknown fetch key '" + key.lexeme + "'")
             .help("valid fetch keys: git, url, tag, hash")
             .build());

      ok = false;

      break;
    }
  }

  if (!match(TokenType::RBrace))
  {
    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedClosingBrace)
           .primary(peek().span, "expected '}' here")
           .help("close the fetch body using '}'")
           .build());

    return false;
  }

  return ok;
}

auto Parser::parse_dependency() -> DependencyNode*
{
  CHECK_FOR_PANIC();

  const auto& keyword = advance();

  if (!check(TokenType::String))
  {
    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedDependencyName)
           .primary(peek().span, "expected quoted package name here")
           .secondary(keyword.span, "dependency declaration starts here")
           .help("provide a quoted package name, e.g. dependency \"fmt\"")
           .build());

    synchronize();

    return nullptr;
  }

  const auto& name = advance();

  auto* node = m_context.make<DependencyNode>();

  node->package     = name.lexeme;
  node->symbol_name = m_context.intern(normalize_symbol_name(name.lexeme));

  //
  // block-less form: dependency "fmt"
  //

  if (!check(TokenType::LBrace))
  {
    node->span = {.begin = keyword.span.begin, .end = name.span.end};

    return node;
  }

  advance();

  while (!check(TokenType::RBrace) && !is_at_end())
  {
    if (m_panic_mode)
    {
      synchronize();
    }

    if (!check(TokenType::Identifier))
    {
      emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedPropertyName)
             .primary(peek().span, "expected dependency key here")
             .help("valid keys: version, components, links, required, fetch")
             .build());

      synchronize();

      break;
    }

    const auto& key = advance();

    if (key.lexeme == "version")
    {
      if (!check(TokenType::String))
      {
        emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedLiteral)
               .primary(peek().span, "expected a quoted version constraint here")
               .help("version constraints look like \">=1.2\"")
               .build());

        synchronize();

        break;
      }

      node->version_constraint = advance().lexeme;
    }
    else if (key.lexeme == "components" || key.lexeme == "links")
    {
      std::vector<std::string> values;

      if (!parse_string_literal_array(values))
      {
        synchronize();

        break;
      }

      if (key.lexeme == "components")
      {
        node->components = std::move(values);
      }
      else
      {
        node->links = std::move(values);
      }
    }
    else if (key.lexeme == "required")
    {
      if (!check(TokenType::KeywordTrue) && !check(TokenType::KeywordFalse))
      {
        emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedLiteral)
               .primary(peek().span, "expected true or false here")
               .secondary(key.span, "'required' declared here")
               .build());

        synchronize();

        break;
      }

      node->required = advance().type == TokenType::KeywordTrue;
    }
    else if (key.lexeme == "fetch")
    {
      FetchSpec spec;

      spec.span = key.span;

      if (!parse_fetch_body(spec))
      {
        synchronize();

        break;
      }

      node->fetch = std::move(spec);
    }
    else
    {
      emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::UnknownBlockKey)
             .primary(key.span, "unknown dependency key '" + key.lexeme + "'")
             .help("valid keys: version, components, links, required, fetch")
             .build());

      synchronize();

      break;
    }
  }

  if (!match(TokenType::RBrace))
  {
    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedClosingBrace)
           .primary(previous().span, "dependency body ends unexpectedly here")
           .secondary(keyword.span, "dependency started here")
           .help("add closing '}'")
           .fixit(previous().span, "}")
           .build());
  }

  node->span = {.begin = keyword.span.begin, .end = previous().span.end};

  return node;
}

auto Parser::parse_generate() -> GenerateNode*
{
  CHECK_FOR_PANIC();

  const auto& keyword = advance();

  if (!check(TokenType::Identifier))
  {
    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedIdentifier)
           .primary(peek().span, "expected generate name here")
           .secondary(keyword.span, "generate declaration starts here")
           .help("provide an identifier naming this generate block")
           .build());

    synchronize();

    return nullptr;
  }

  const auto& name = advance();

  auto* node = m_context.make<GenerateNode>();

  node->name = m_context.intern(name.lexeme);

  if (!match(TokenType::LBrace))
  {
    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedOpeningBrace)
           .primary(peek().span, "expected '{' here")
           .secondary(name.span, "generate declared here")
           .help("add '{' to begin the generate body")
           .fixit({.begin = name.span.end, .end = name.span.end}, " {")
           .build());

    synchronize();

    return nullptr;
  }

  while (!check(TokenType::RBrace) && !is_at_end())
  {
    if (m_panic_mode)
    {
      synchronize();
    }

    if (!check(TokenType::Identifier))
    {
      emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedPropertyName)
             .primary(peek().span, "expected generate key here")
             .help("valid keys: inputs, outputs, command")
             .build());

      synchronize();

      break;
    }

    const auto& key = advance();

    if (key.lexeme == "inputs" || key.lexeme == "outputs")
    {
      auto* expression = parse_expression();

      auto* array = dynamic_cast<ArrayNode*>(expression);

      if (!array)
      {
        emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedOpeningBracket)
               .primary(key.span, "'" + key.lexeme + "' requires an array of paths")
               .help("write " + key.lexeme + " [ \"path\", ... ]")
               .build());

        synchronize();

        break;
      }

      if (key.lexeme == "inputs")
      {
        node->inputs = array;
      }
      else
      {
        node->outputs = array;
      }
    }
    else if (key.lexeme == "command")
    {
      node->command = parse_expression();

      if (!node->command)
      {
        emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedExpression)
               .primary(peek().span, "expected command string here")
               .secondary(key.span, "'command' declared here")
               .build());

        synchronize();

        break;
      }
    }
    else
    {
      emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::UnknownBlockKey)
             .primary(key.span, "unknown generate key '" + key.lexeme + "'")
             .help("valid keys: inputs, outputs, command")
             .build());

      synchronize();

      break;
    }
  }

  if (!match(TokenType::RBrace))
  {
    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedClosingBrace)
           .primary(previous().span, "generate body ends unexpectedly here")
           .secondary(keyword.span, "generate started here")
           .help("add closing '}'")
           .fixit(previous().span, "}")
           .build());
  }

  if (!node->outputs || !node->command)
  {
    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedPropertyValue)
           .primary({.begin = keyword.span.begin, .end = previous().span.end},
                    "generate block requires 'outputs' and 'command'")
           .help("a generate block declares outputs [...] and a command string")
           .build());
  }

  node->span = {.begin = keyword.span.begin, .end = previous().span.end};

  return node;
}

auto Parser::parse_test() -> TestNode*
{
  CHECK_FOR_PANIC();

  const auto& keyword = advance();

  if (!check(TokenType::String))
  {
    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedTestName)
           .primary(peek().span, "expected quoted test name here")
           .secondary(keyword.span, "test declaration starts here")
           .help("provide a quoted test name, e.g. test \"lexer\" { ... }")
           .build());

    synchronize();

    return nullptr;
  }

  const auto& name = advance();

  auto* node = m_context.make<TestNode>();

  node->name = m_context.intern(name.lexeme);

  if (!match(TokenType::LBrace))
  {
    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedOpeningBrace)
           .primary(peek().span, "expected '{' here")
           .secondary(name.span, "test declared here")
           .help("add '{' to begin the test body")
           .fixit({.begin = name.span.end, .end = name.span.end}, " {")
           .build());

    synchronize();

    return nullptr;
  }

  while (!check(TokenType::RBrace) && !is_at_end())
  {
    if (m_panic_mode)
    {
      synchronize();
    }

    if (!check(TokenType::Identifier))
    {
      emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedPropertyName)
             .primary(peek().span, "expected test key here")
             .help("valid keys: run, args, timeout")
             .build());

      synchronize();

      break;
    }

    const auto& key = advance();

    if (key.lexeme == "run")
    {
      if (!check(TokenType::Identifier))
      {
        emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedIdentifier)
               .primary(peek().span, "expected a target name here")
               .secondary(key.span, "'run' declared here")
               .help("run names an executable target, e.g. run lexer_tests")
               .build());

        synchronize();

        break;
      }

      const auto& target = advance();

      auto* identifier = m_context.make<IdentifierNode>();

      identifier->name = m_context.intern(target.lexeme);
      identifier->span = target.span;

      node->run_target = identifier;
    }
    else if (key.lexeme == "args")
    {
      auto* expression = parse_expression();

      auto* array = dynamic_cast<ArrayNode*>(expression);

      if (!array)
      {
        emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedOpeningBracket)
               .primary(key.span, "'args' requires an array of strings")
               .help("write args [ \"--verbose\", ... ]")
               .build());

        synchronize();

        break;
      }

      node->args = array;
    }
    else if (key.lexeme == "timeout")
    {
      if (!check(TokenType::Number))
      {
        emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedLiteral)
               .primary(peek().span, "expected a timeout in seconds here")
               .secondary(key.span, "'timeout' declared here")
               .build());

        synchronize();

        break;
      }

      const auto& seconds = advance();

      std::int64_t parsed = 0;

      const auto* begin = seconds.lexeme.data();
      const auto* end   = begin + seconds.lexeme.size();

      const auto conv = std::from_chars(begin, end, parsed);

      node->timeout = conv.ec == std::errc{} ? parsed : std::int64_t{0};
    }
    else
    {
      emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::UnknownBlockKey)
             .primary(key.span, "unknown test key '" + key.lexeme + "'")
             .help("valid keys: run, args, timeout")
             .build());

      synchronize();

      break;
    }
  }

  if (!match(TokenType::RBrace))
  {
    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedClosingBrace)
           .primary(previous().span, "test body ends unexpectedly here")
           .secondary(keyword.span, "test started here")
           .help("add closing '}'")
           .fixit(previous().span, "}")
           .build());
  }

  if (!node->run_target)
  {
    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedPropertyValue)
           .primary({.begin = keyword.span.begin, .end = previous().span.end},
                    "test block requires a 'run' target")
           .help("run names the executable target the test executes")
           .build());
  }

  node->span = {.begin = keyword.span.begin, .end = previous().span.end};

  return node;
}

auto Parser::parse_subdir() -> SubdirNode*
{
  CHECK_FOR_PANIC();

  const auto& keyword = advance();

  if (!check(TokenType::String))
  {
    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedSubdirPath)
           .primary(peek().span, "expected quoted directory path here")
           .secondary(keyword.span, "subdir statement starts here")
           .help("provide a quoted directory, e.g. subdir \"tests\"")
           .build());

    synchronize();

    return nullptr;
  }

  const auto& path = advance();

  auto* node = m_context.make<SubdirNode>();

  node->path = path.lexeme;
  node->span = {.begin = keyword.span.begin, .end = path.span.end};

  return node;
}

auto Parser::parse_install_headers() -> InstallHeadersNode*
{
  CHECK_FOR_PANIC();

  const auto& keyword = advance();

  auto* node = m_context.make<InstallHeadersNode>();

  auto* expression = parse_expression();

  auto* array = dynamic_cast<ArrayNode*>(expression);

  if (!array)
  {
    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedOpeningBracket)
           .primary(peek().span, "expected an array of paths here")
           .secondary(keyword.span, "install_headers starts here")
           .help("write install_headers [ \"include/foo\", ... ]")
           .build());

    synchronize();

    return nullptr;
  }

  node->files = array;
  node->span  = {.begin = keyword.span.begin, .end = previous().span.end};

  return node;
}

auto Parser::parse_install_data() -> InstallDataNode*
{
  CHECK_FOR_PANIC();

  const auto& keyword = advance();

  auto* node = m_context.make<InstallDataNode>();

  auto* expression = parse_expression();

  auto* array = dynamic_cast<ArrayNode*>(expression);

  if (!array)
  {
    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedOpeningBracket)
           .primary(peek().span, "expected an array of files here")
           .secondary(keyword.span, "install_data starts here")
           .help("write install_data [ \"docs/melon.1\" ] dir \"share/man/man1\"")
           .build());

    synchronize();

    return nullptr;
  }

  node->files = array;

  if (!check(TokenType::Identifier) || peek().lexeme != "dir")
  {
    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedInstallDir)
           .primary(peek().span, "expected 'dir \"...\"' here")
           .secondary(keyword.span, "install_data starts here")
           .help("install_data requires a destination directory")
           .build());

    synchronize();

    return nullptr;
  }

  advance();

  if (!check(TokenType::String))
  {
    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedInstallDir)
           .primary(peek().span, "expected a quoted directory here")
           .help("write dir \"share/man/man1\"")
           .build());

    synchronize();

    return nullptr;
  }

  node->dir  = advance().lexeme;
  node->span = {.begin = keyword.span.begin, .end = previous().span.end};

  return node;
}

auto Parser::parse_property() -> PropertyNode*
{
  CHECK_FOR_PANIC();

  auto* node = m_context.make<PropertyNode>();

  //
  // property name
  //

  if (!check(TokenType::Identifier))
  {
    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedPropertyName)
           .primary(peek().span, "expected identifier here")
           .help("properties require an identifier name")
           .build());

    synchronize();

    return nullptr;
  }

  const auto& name = advance();

  if (!validate_identifier(name, "property"))
  {
    recover();

    return nullptr;
  }

  //
  // optional visibility
  //

  Visibility visibility = Visibility::Default;

  if (match(TokenType::KeywordPublic))
  {
    visibility = Visibility::Public;
  }
  else if (match(TokenType::KeywordPrivate))
  {
    visibility = Visibility::Private;
  }
  else if (match(TokenType::KeywordInterface))
  {
    visibility = Visibility::Interface;
  }

  //
  // malformed array heuristic
  //

  if (is_expression_start(peek().type) && peek(1).type == TokenType::Comma)
  {
    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedOpeningBracket)
           .primary(peek().span, "missing '[' before array elements")
           .secondary(name.span, "property declared here")
           .help("wrap list values using '[' and ']'")
           .fixit({.begin = peek().span.begin, .end = peek().span.begin}, "[ ")
           .build());

    return nullptr;
  }

  //
  // property value
  //

  auto value = parse_expression();

  if (!value)
  {
    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedPropertyValue)
           .secondary(name.span, "property declared here")
           .primary(peek().span, "expected value here")
           .help("provide a value after the property name")
           .build());

    synchronize();

    return nullptr;
  }

  //
  // semantic data
  //

  node->name = m_context.intern(name.lexeme);

  node->visibility = visibility;

  node->value = std::move(value);

  //
  // full span
  //

  node->span = {.begin = name.span.begin, .end = node->value->span.end};

  return node;
}

auto Parser::validate_identifier(const Token& token, const std::string& context) -> bool
{
  //
  // lexer should already guarantee this,
  // but semantic validation still matters
  //

  if (token.lexeme.empty())
  {
    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedIdentifier)
           .primary(token.span, "empty identifier here")
           .help("provide a valid identifier name")
           .build());

    return false;
  }

  //
  // reserved keywords
  //

  switch (token.type)
  {
    case TokenType::KeywordProject:
    case TokenType::KeywordExecutable:
    case TokenType::KeywordStaticLibrary:
    case TokenType::KeywordSharedLibrary:
    case TokenType::KeywordInterface:
    case TokenType::KeywordIf:
    case TokenType::KeywordElse:
    case TokenType::KeywordMessage:
    case TokenType::KeywordOption:
    case TokenType::KeywordLet:
    case TokenType::KeywordRaw:
    case TokenType::KeywordDependency:
    case TokenType::KeywordCheck:
    case TokenType::KeywordGenerate:
    case TokenType::KeywordTest:
    case TokenType::KeywordSubdir:
    case TokenType::KeywordInstallHeaders:
    case TokenType::KeywordInstallData:
    case TokenType::KeywordTrue:
    case TokenType::KeywordFalse:

      emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ReservedKeywordAsIdentifier)
             .primary(token.span, "'" + token.lexeme + "' is reserved")
             .help("choose a different identifier name")

             .build());

      return false;

    default:
      break;
  }

  //
  // future:
  // naming conventions
  // unicode restrictions
  // platform restrictions
  //

  return true;
}

auto Parser::parse_expression() -> ExpressionNode*
{
  CHECK_FOR_PANIC();

  return parse_logical_or();
}

auto Parser::parse_logical_or() -> ExpressionNode*
{
  CHECK_FOR_PANIC();

  auto* left = parse_logical_and();

  if (!left)
  {
    return nullptr;
  }

  while (check(TokenType::PipePipe) || check(TokenType::KeywordOr))
  {
    advance();

    auto* right = parse_logical_and();

    if (!right)
    {
      emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedExpression)
             .primary(peek().span, "expected expression after 'or' / '||'")
             .help("provide a right-hand operand")
             .build());

      return left;
    }

    auto* node  = m_context.make<BinaryOpNode>();
    node->op    = BinaryOperator::LogicalOr;
    node->left  = left;
    node->right = right;
    node->span  = {.begin = left->span.begin, .end = right->span.end};

    left = node;
  }

  return left;
}

auto Parser::parse_logical_and() -> ExpressionNode*
{
  CHECK_FOR_PANIC();

  auto* left = parse_equality();

  if (!left)
  {
    return nullptr;
  }

  while (check(TokenType::AmpAmp) || check(TokenType::KeywordAnd))
  {
    advance();

    auto* right = parse_equality();

    if (!right)
    {
      emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedExpression)
             .primary(peek().span, "expected expression after 'and' / '&&'")
             .help("provide a right-hand operand")
             .build());

      return left;
    }

    auto* node  = m_context.make<BinaryOpNode>();
    node->op    = BinaryOperator::LogicalAnd;
    node->left  = left;
    node->right = right;
    node->span  = {.begin = left->span.begin, .end = right->span.end};

    left = node;
  }

  return left;
}

auto Parser::parse_equality() -> ExpressionNode*
{
  CHECK_FOR_PANIC();

  auto* left = parse_comparison();

  if (!left)
  {
    return nullptr;
  }

  while (check(TokenType::EqualEqual) || check(TokenType::BangEqual))
  {
    const BinaryOperator op =
      check(TokenType::EqualEqual) ? BinaryOperator::Equal : BinaryOperator::NotEqual;

    advance();

    auto* right = parse_comparison();

    if (!right)
    {
      emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedExpression)
             .primary(peek().span, "expected expression after comparison operator")
             .help("provide a right-hand operand")
             .build());

      return left;
    }

    auto* node  = m_context.make<BinaryOpNode>();
    node->op    = op;
    node->left  = left;
    node->right = right;
    node->span  = {.begin = left->span.begin, .end = right->span.end};

    left = node;
  }

  return left;
}

auto Parser::parse_comparison() -> ExpressionNode*
{
  CHECK_FOR_PANIC();

  auto* left = parse_concat();

  if (!left)
  {
    return nullptr;
  }

  while (check(TokenType::Less) || check(TokenType::Greater) || check(TokenType::LessEqual) ||
         check(TokenType::GreaterEqual))
  {
    BinaryOperator op = BinaryOperator::Less;

    if (check(TokenType::Greater))
    {
      op = BinaryOperator::Greater;
    }
    else if (check(TokenType::LessEqual))
    {
      op = BinaryOperator::LessEqual;
    }
    else if (check(TokenType::GreaterEqual))
    {
      op = BinaryOperator::GreaterEqual;
    }

    advance();

    auto* right = parse_concat();

    if (!right)
    {
      emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedExpression)
             .primary(peek().span, "expected expression after comparison operator")
             .help("provide a right-hand operand")
             .build());

      return left;
    }

    auto* node  = m_context.make<BinaryOpNode>();
    node->op    = op;
    node->left  = left;
    node->right = right;
    node->span  = {.begin = left->span.begin, .end = right->span.end};

    left = node;
  }

  return left;
}

auto Parser::parse_concat() -> ExpressionNode*
{
  CHECK_FOR_PANIC();

  auto* left = parse_unary();

  if (!left)
  {
    return nullptr;
  }

  while (check(TokenType::Plus))
  {
    advance();

    auto* right = parse_unary();

    if (!right)
    {
      emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedExpression)
             .primary(peek().span, "expected expression after '+'")
             .help("provide a right-hand operand")
             .build());

      return left;
    }

    auto* node  = m_context.make<BinaryOpNode>();
    node->op    = BinaryOperator::Concat;
    node->left  = left;
    node->right = right;
    node->span  = {.begin = left->span.begin, .end = right->span.end};

    left = node;
  }

  return left;
}

auto Parser::parse_unary() -> ExpressionNode*
{
  CHECK_FOR_PANIC();

  if (check(TokenType::Bang) || check(TokenType::KeywordNot))
  {
    const auto& op_token = advance();

    auto* operand = parse_unary();

    if (!operand)
    {
      emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedExpression)
             .primary(peek().span, "expected expression after 'not' / '!'")
             .help("provide an operand to negate")
             .build());

      return nullptr;
    }

    auto* node    = m_context.make<UnaryOpNode>();
    node->op      = UnaryOperator::Not;
    node->operand = operand;
    node->span    = {.begin = op_token.span.begin, .end = operand->span.end};

    return node;
  }

  return parse_primary();
}

auto Parser::parse_primary() -> ExpressionNode*
{
  CHECK_FOR_PANIC();

  //
  // parenthesised sub-expression - lets users override precedence and reads
  // naturally for grouped conditions like `(a or b) and c`.
  //

  if (check(TokenType::LParen))
  {
    const auto& open = advance();

    auto* inner = parse_expression();

    if (!inner)
    {
      emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedExpression)
             .primary(peek().span, "expected expression inside '(' here")
             .secondary(open.span, "opening parenthesis here")
             .help("provide an expression to group")
             .build());

      return nullptr;
    }

    if (!match(TokenType::RParen))
    {
      emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedClosingBrace)
             .primary(peek().span, "expected ')' here")
             .secondary(open.span, "opening parenthesis here")
             .help("add ')' to close the grouped expression")
             .build());

      return inner;
    }

    inner->span = {.begin = open.span.begin, .end = previous().span.end};

    return inner;
  }

  //
  // arrays
  //

  if (check(TokenType::LBracket))
  {
    return parse_array();
  }

  //
  // feature checks: check has_header "unistd.h"
  //

  if (check(TokenType::KeywordCheck))
  {
    return parse_check_expression();
  }

  //
  // identifier and attribute expressions
  //

  if (check(TokenType::Identifier))
  {
    return parse_identifier_expression();
  }

  //
  // literals
  //

  if (check(TokenType::String) || check(TokenType::Number) || check(TokenType::KeywordTrue) ||
      check(TokenType::KeywordFalse))
  {
    return parse_literal();
  }

  return nullptr;
}

auto Parser::parse_check_expression() -> CheckNode*
{
  CHECK_FOR_PANIC();

  const auto& keyword = advance();

  if (!check(TokenType::Identifier))
  {
    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedIdentifier)
           .primary(peek().span, "expected a check kind here")
           .secondary(keyword.span, "check expression starts here")
           .help("valid checks: has_header, has_function, has_flag")
           .build());

    return nullptr;
  }

  const auto& kind = advance();

  auto* node = m_context.make<CheckNode>();

  node->check_kind = m_context.intern(kind.lexeme);

  node->argument = parse_primary();

  if (!node->argument)
  {
    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedExpression)
           .primary(peek().span, "expected check argument here")
           .secondary(kind.span, "check kind declared here")
           .help("provide the header, function, or flag to probe")
           .build());

    return nullptr;
  }

  node->span = {.begin = keyword.span.begin, .end = node->argument->span.end};

  return node;
}

auto Parser::parse_literal() -> ExpressionNode*
{
  if (!check(TokenType::String) && !check(TokenType::Number) && !check(TokenType::KeywordTrue) &&
      !check(TokenType::KeywordFalse))
  {
    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedExpression)
           .primary(peek().span, "expected literal here")
           .help("expected string, number or boolean literal")
           .build());

    return nullptr;
  }

  const auto& token = advance();

  //
  // strings get a second look — if the lexeme contains unescaped `${...}`
  // segments we lift it into an InterpolatedStringNode so the configure step
  // can resolve each referenced path. Plain strings stay LiteralNode.
  //

  if (token.type == TokenType::String)
  {
    return build_string_expression(token);
  }

  auto* node = m_context.make<LiteralNode>();

  switch (token.type)
  {
    case TokenType::Number:
    {
      //
      // the lexer validates fit in int64_t and emits L005 on overflow, but
      // we still use from_chars (no exceptions, no locale) here instead of
      // stoll so a stale token from a future caller never crashes the parser.
      //

      node->type = LiteralType::Integer;

      std::int64_t parsed = 0;

      const auto* begin = token.lexeme.data();
      const auto* end   = begin + token.lexeme.size();

      auto conv = std::from_chars(begin, end, parsed);

      node->value = conv.ec == std::errc{} ? parsed : std::int64_t{0};

      break;
    }

    case TokenType::KeywordTrue:
    {
      node->type  = LiteralType::Boolean;
      node->value = true;

      break;
    }

    case TokenType::KeywordFalse:
    {
      node->type  = LiteralType::Boolean;
      node->value = false;

      break;
    }

    default:
      break;
  }

  node->span = token.span;

  return node;
}

auto Parser::build_string_expression(const Token& token) -> ExpressionNode*
{
  //
  // scan the post-escape lexeme for `${path}` segments. `\$` (kept as two
  // bytes by the lexer) produces a literal '$' and never starts an
  // interpolation. We use byte indices inside the lexeme rather than source
  // spans because escapes may have shifted column counts — the token's
  // overall span still covers the literal, which is precise enough for
  // diagnostics on the string as a whole.
  //

  const std::string& text = token.lexeme;

  std::vector<StringSegment> segments;

  std::string buffer;

  bool saw_interpolation = false;

  std::size_t i = 0;

  while (i < text.size())
  {
    if (text[i] == '\\' && i + 1 < text.size() && text[i + 1] == '$')
    {
      buffer += '$';

      i += 2;

      continue;
    }

    if (text[i] == '$' && i + 1 < text.size() && text[i + 1] == '{')
    {
      const std::size_t close = text.find('}', i + 2);

      if (close == std::string::npos)
      {
        //
        // unterminated `${...}` — treat as literal text and let the rest of
        // the file lex/parse so we don't cascade.
        //

        buffer.append(text, i, std::string::npos);

        i = text.size();

        break;
      }

      const std::string_view path{text.data() + i + 2, close - (i + 2)};

      if (!buffer.empty())
      {
        StringSegment literal_segment;
        literal_segment.kind = StringSegmentKind::Literal;
        literal_segment.text = buffer;

        segments.push_back(std::move(literal_segment));

        buffer.clear();
      }

      StringSegment segment;

      segment.kind = StringSegmentKind::Interpolation;
      segment.text = std::string(path);
      segment.span = token.span;

      segments.push_back(std::move(segment));

      saw_interpolation = true;

      i = close + 1;

      continue;
    }

    buffer += text[i];

    ++i;
  }

  if (!saw_interpolation)
  {
    //
    // no `${...}` — keep the original LiteralNode shape so downstream code
    // (sources, defines, etc.) does not have to know about interpolation.
    //

    auto* literal = m_context.make<LiteralNode>();

    literal->type  = LiteralType::String;
    literal->value = buffer;
    literal->span  = token.span;

    return literal;
  }

  if (!buffer.empty())
  {
    StringSegment tail;
    tail.kind = StringSegmentKind::Literal;
    tail.text = std::move(buffer);

    segments.push_back(std::move(tail));
  }

  auto* node = m_context.make<InterpolatedStringNode>();

  node->segments = std::move(segments);
  node->span     = token.span;

  return node;
}

auto Parser::parse_array() -> ArrayNode*
{
  CHECK_FOR_PANIC();

  auto* node = m_context.make<ArrayNode>();

  //
  // opening bracket
  //

  if (!check(TokenType::LBracket))
  {
    return nullptr;
  }

  const auto& begin = advance();

  while (!check(TokenType::RBracket) && !check(TokenType::EndOfFile))
  {
    //
    // unexpected block close
    //

    if (check(TokenType::RBrace))
    {
      emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedClosingBracket)
             .primary(peek().span, "expected ']' before block close")
             .secondary(begin.span, "array begins here")
             .help("close the array using ']'")
             .fixit({.begin = peek().span.begin, .end = peek().span.begin}, "]")
             .build());

      return nullptr;
    }

    auto expression = parse_expression();

    if (!expression)
    {
      //
      // localized recovery
      //

      while (!check(TokenType::RBracket) && !check(TokenType::RBrace) &&
             !check(TokenType::EndOfFile))
      {
        advance();
      }

      return nullptr;
    }

    const auto last_span = expression->span;

    node->elements.push_back(std::move(expression));

    //
    // comma
    //

    if (check(TokenType::Comma))
    {
      advance();

      //
      // trailing comma support
      //

      if (check(TokenType::RBracket))
      {
        break;
      }

      continue;
    }

    //
    // normal end
    //

    if (check(TokenType::RBracket))
    {
      break;
    }

    //
    // eof recovery
    //

    if (check(TokenType::EndOfFile))
    {
      emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::UnexpectedEndOfFile)
             .primary(previous().span, "array ends unexpectedly here")
             .secondary(begin.span, "array begins here")
             .help("add closing ']'")
             .fixit({.begin = previous().span.end, .end = previous().span.end}, "]")
             .build());

      return nullptr;
    }

    //
    // missing comma
    //

    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedComma)
           .primary({.begin = last_span.end, .end = last_span.end}, "expected ',' here")
           .secondary(begin.span, "array begins here")
           .help("add ',' between array elements")
           .fixit({.begin = last_span.end, .end = last_span.end}, ",")
           .build());

    //
    // localized recovery
    //

    while (!check(TokenType::Comma) && !check(TokenType::RBracket) && !check(TokenType::RBrace) &&
           !check(TokenType::EndOfFile))
    {
      advance();
    }

    //
    // recovery comma
    //

    if (check(TokenType::Comma))
    {
      advance();
      continue;
    }

    break;
  }

  //
  // closing bracket
  //

  if (!match(TokenType::RBracket))
  {
    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedClosingBracket)
           .primary(peek().span, "expected ']' here")
           .secondary(begin.span, "array begins here")
           .help("close the array using ']'")
           .fixit({.begin = peek().span.begin, .end = peek().span.begin}, "]")
           .build());

    return nullptr;
  }

  node->span = {.begin = begin.span.begin, .end = previous().span.end};

  return node;
}

auto Parser::parse_project() -> ProjectNode*
{
  CHECK_FOR_PANIC();

  auto* node = m_context.make<ProjectNode>();

  //
  // project keyword
  //

  if (!check(TokenType::KeywordProject))
  {
    return nullptr;
  }

  const auto& keyword = advance();

  //
  // project name
  //

  if (!check(TokenType::String))
  {
    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedProjectName)
           .primary(peek().span, "expected string literal here")
           .secondary(keyword.span, "project declaration starts here")
           .help("add a quoted project name")
           .fixit({.begin = keyword.span.end, .end = keyword.span.end}, " \"my_project\"")
           .build());

    synchronize();

    return nullptr;
  }

  const auto& name = advance();

  //
  // opening brace
  //

  if (!match(TokenType::LBrace))
  {
    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedOpeningBrace)
           .primary({.begin = name.span.end, .end = name.span.end}, "expected '{' here")
           .secondary(name.span, "project name declared here")
           .help("add '{' to begin the project block")
           .fixit({.begin = name.span.end, .end = name.span.end}, " {")
           .build());

    synchronize();

    return nullptr;
  }

  node->name = m_context.intern(name.lexeme);

  node->statements = parse_block();

  node->span = {.begin = keyword.span.begin,

                .end = previous().span.end};

  return node;
}

auto Parser::parse_target() -> TargetNode*
{
  CHECK_FOR_PANIC();

  auto* node = m_context.make<TargetNode>();

  const auto& keyword = advance();

  switch (keyword.type)
  {
    case TokenType::KeywordExecutable:
      node->type = TargetType::Executable;
      break;

    case TokenType::KeywordStaticLibrary:
      node->type = TargetType::StaticLibrary;
      break;

    case TokenType::KeywordSharedLibrary:
      node->type = TargetType::SharedLibrary;
      break;

    case TokenType::KeywordInterface:
      node->type = TargetType::Interface;
      break;

    default:
      break;
  }

  //
  // target name
  //

  if (!check(TokenType::String))
  {
    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedTargetName)
           .primary(peek().span, "expected string literal here")
           .help("add a quoted target name")
           .fixit(peek().span, "\"target\"")
           .build());

    synchronize();

    return nullptr;
  }

  const auto& name = advance();

  //
  // block open
  //

  if (!match(TokenType::LBrace))
  {
    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedOpeningBrace)
           .primary(name.span, "target declared here")
           .help("add '{' to begin target block")
           .fixit({.begin = name.span.end, .end = name.span.end}, " {")
           .build());

    synchronize();

    return nullptr;
  }

  node->name = m_context.intern(name.lexeme);

  node->statements = parse_block();

  node->span = {.begin = keyword.span.begin,

                .end = previous().span.end};

  return node;
}

auto Parser::parse_block() -> NodeList<StatementNode>
{
  NodeList<StatementNode> statements;

  while (!check(TokenType::RBrace) && !is_at_end())
  {
    if (m_panic_mode)
    {
      synchronize();
    }

    size_t before = m_current;

    auto statement = parse_statement();

    if (statement)
    {
      statements.push_back(statement);
    }

    //
    // infinite loop protection
    //

    if (m_current == before)
    {
      advance();
    }
  }

  if (check(TokenType::RBrace))
  {
    advance();
  }
  else
  {
    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedClosingBrace)
           .primary(previous().span, "block ends unexpectedly here")
           .help("add closing '}'")
           .fixit(previous().span, "}")
           .build());
  }

  return statements;
}

auto Parser::is_at_end() const -> bool { return check(TokenType::EndOfFile); }

auto Parser::peek(size_t offset) const -> const Token&
{
  size_t index = m_current + offset;

  if (index >= m_tokens.size())
  {
    return m_tokens.back();
  }

  return m_tokens[index];
}

auto Parser::previous() const -> const Token&
{
  if (m_current == 0)
  {
    return m_tokens.front();
  }

  return m_tokens[m_current - 1];
}

auto Parser::advance() -> const Token&
{
  if (!is_at_end())
  {
    ++m_current;
  }

  return previous();
}

auto Parser::check(TokenType type) const -> bool { return peek().type == type; }

auto Parser::match(TokenType type) -> bool
{
  if (!check(type))
  {
    return false;
  }

  advance();

  return true;
}

void Parser::recover()
{
  if (!is_at_end())
  {
    advance();
  }

  synchronize();
}

void Parser::synchronize()
{
  while (!is_at_end())
  {
    switch (peek().type)
    {
      case TokenType::KeywordProject:
      case TokenType::KeywordExecutable:
      case TokenType::KeywordStaticLibrary:
      case TokenType::KeywordSharedLibrary:
      case TokenType::KeywordInterface:
      case TokenType::KeywordRaw:
      case TokenType::KeywordIf:
      case TokenType::KeywordElse:
      case TokenType::KeywordOption:
      case TokenType::KeywordLet:
      case TokenType::KeywordMessage:
      case TokenType::KeywordDependency:
      case TokenType::KeywordGenerate:
      case TokenType::KeywordTest:
      case TokenType::KeywordSubdir:
      case TokenType::KeywordInstallHeaders:
      case TokenType::KeywordInstallData:
      case TokenType::RBrace:
      case TokenType::Identifier:
      case TokenType::RBracket:
        m_panic_mode = false;
        return;

      default:
        break;
    }

    advance();
  }

  // eof recovery
  m_panic_mode = false;
}

} // namespace Melon
