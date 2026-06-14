#include <charconv>
#include <cstdint>
#include <system_error>

#include <Melon/AST/IdentifierNode.hpp>
#include <Melon/AST/QualifiedIdentifierNode.hpp>
#include <Melon/Diagnostics/DiagnosticBuilder.hpp>
#include <Melon/Parser/Parser.hpp>
#include <Melon/Parser/ParserUtils.hpp>
#include <Melon/Support/RawBlockPreprocessor.hpp>

#define CHECK_FOR_PANIC() \
  if (m_panic_mode)       \
  {                       \
    return nullptr;       \
  }

namespace Melon
{

static auto is_expression_start(TokenType type) -> bool
{
  switch (type)
  {
    case TokenType::Identifier:
    case TokenType::String:
    case TokenType::Number:
    case TokenType::KeywordTrue:
    case TokenType::KeywordFalse:
    case TokenType::LBracket:
      return true;

    default:
      return false;
  }
}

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

auto Parser::parse_namespace() -> NamespaceNode*
{
  CHECK_FOR_PANIC();

  auto* node = m_context.make<NamespaceNode>();

  //
  // namespace keyword already matched
  //

  const auto& keyword = previous();

  //
  // namespace name
  //

  if (!check(TokenType::Identifier))
  {
    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedIdentifier)
           .primary(peek().span, "expected namespace identifier here")
           .secondary(keyword.span, "namespace declaration starts here")
           .help("provide a namespace name")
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
           .primary(peek().span, "expected '{' here")
           .secondary(name.span, "namespace declared here")
           .help("add '{' to begin namespace block")
           .fixit({.begin = name.span.end, .end = name.span.end}, " {")
           .build());

    synchronize();

    return nullptr;
  }

  //
  // semantic data
  //

  node->name = m_context.intern(name.lexeme);

  //
  // nested statements
  //

  node->statements = parse_block();

  //
  // full span
  //

  node->span = {.begin = keyword.span.begin, .end = previous().span.end};

  return node;
}

auto Parser::parse_identifier_expression() -> ExpressionNode*
{
  CHECK_FOR_PANIC();

  //
  // first identifier
  //

  if (!check(TokenType::Identifier))
  {
    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedIdentifier)
           .primary(peek().span, "expected identifier here")
           .build());

    return nullptr;
  }

  //
  // consume first identifier
  //

  const auto& first = advance();

  //
  // simple identifier
  //

  if (!check(TokenType::ColonColon))
  {
    auto* node = m_context.make<IdentifierNode>();

    node->name = m_context.intern(first.lexeme);

    node->span = first.span;

    return node;
  }

  //
  // qualified identifier
  //

  auto* node = m_context.make<QualifiedIdentifierNode>();

  node->parts.push_back(m_context.intern(first.lexeme));

  node->span.begin = first.span.begin;

  //
  // parse path
  //

  while (match(TokenType::ColonColon))
  {
    if (!check(TokenType::Identifier))
    {
      emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedIdentifier)
             .primary(peek().span, "expected identifier after '::'")
             .help("qualified identifiers require a valid symbol path")
             .build());

      return node;
    }

    const auto& segment = advance();

    node->parts.push_back(m_context.intern(segment.lexeme));

    node->span.end = segment.span.end;
  }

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

  if (match(TokenType::KeywordNamespace))
  {
    return parse_namespace();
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

  if (check(TokenType::KeywordInclude))
  {
    return parse_include();
  }

  if (check(TokenType::KeywordFetchContent))
  {
    return parse_fetch_content();
  }

  if (check(TokenType::KeywordPackage))
  {
    return parse_package();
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

  if (!check(TokenType::RawBlock))
  {
    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedOpeningBrace)
           .primary(peek().span, "expected raw block here")
           .secondary(keyword.span, "raw statement starts here")
           .help("write native build-system code inside 'raw { ... }'")
           .build());

    synchronize();

    return nullptr;
  }

  const auto& block = advance();

  auto* node = m_context.make<NativeBlockNode>();

  //
  // run preprocessor directives (@WS:N, @FORMAT, @LINT).
  // diagnostics bypass Parser::emit on purpose: they are local to the
  // raw block and must not trip the parser into panic mode, which would
  // suppress all subsequent unrelated errors.
  //
  auto preprocessed = preprocess_raw_block(block.lexeme, block.span.begin);

  for (auto& diagnostic : preprocessed.diagnostics)
  {
    m_diagnostics.push_back(std::move(diagnostic));
  }

  node->code = std::move(preprocessed.processed);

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

  if (match(TokenType::Equal))
  {
    // optional readability separator
  }

  node->default_value = parse_expression();

  if (!node->default_value)
  {
    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedExpression)
           .primary(peek().span, "expected option default value here")
           .secondary(name.span, "option declared here")
           .help("provide a boolean, string, number, or identifier value")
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
           .help("provide a literal or identifier value")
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
           .help("provide a boolean, variable, or option name")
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

auto Parser::parse_include() -> IncludeNode*
{
  CHECK_FOR_PANIC();

  const auto& keyword = advance();

  auto* node = m_context.make<IncludeNode>();

  node->path = parse_expression();

  if (!node->path)
  {
    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedIncludePath)
           .primary(peek().span, "expected include path here")
           .secondary(keyword.span, "include statement starts here")
           .help("provide a string path or identifier referencing a build-system fragment")
           .build());

    synchronize();

    return nullptr;
  }

  node->span = {.begin = keyword.span.begin, .end = node->path->span.end};

  return node;
}

auto Parser::parse_fetch_content() -> FetchContentNode*
{
  CHECK_FOR_PANIC();

  const auto& keyword = advance();

  if (!check(TokenType::Identifier))
  {
    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedFetchContentName)
           .primary(peek().span, "expected fetch_content name here")
           .secondary(keyword.span, "fetch_content declaration starts here")
           .help("provide an identifier naming the fetched package")
           .build());

    synchronize();

    return nullptr;
  }

  const auto& name = advance();

  auto* node = m_context.make<FetchContentNode>();

  node->name = m_context.intern(name.lexeme);

  if (!match(TokenType::LBrace))
  {
    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedOpeningBrace)
           .primary(peek().span, "expected '{' here")
           .secondary(name.span, "fetch_content declared here")
           .help("add '{' to begin fetch_content body")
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

    size_t before = m_current;

    if (!check(TokenType::Identifier))
    {
      emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedPropertyName)
             .primary(peek().span, "expected property name here")
             .secondary(keyword.span, "fetch_content body started here")
             .help("each entry inside fetch_content is a 'key value' pair, e.g. url \"...\"")
             .build());

      synchronize();

      if (m_current == before)
      {
        advance();
      }

      continue;
    }

    auto* property = parse_property();

    if (property)
    {
      node->properties.push_back(property);
    }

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
           .primary(previous().span, "fetch_content body ends unexpectedly here")
           .secondary(keyword.span, "fetch_content started here")
           .help("add closing '}'")
           .fixit(previous().span, "}")
           .build());
  }

  node->span = {.begin = keyword.span.begin, .end = previous().span.end};

  return node;
}

auto Parser::parse_package() -> PackageNode*
{
  CHECK_FOR_PANIC();

  const auto& keyword = advance();

  if (!check(TokenType::String))
  {
    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedPackageName)
           .primary(peek().span, "expected package name here")
           .secondary(keyword.span, "package declaration starts here")
           .help("provide a quoted package name, e.g. package \"fmt\"")
           .build());

    synchronize();

    return nullptr;
  }

  const auto& name = advance();

  auto* node = m_context.make<PackageNode>();

  node->name = m_context.intern(name.lexeme);
  node->span = {.begin = keyword.span.begin, .end = name.span.end};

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

auto Parser::parse_identifier() -> IdentifierNode*
{
  CHECK_FOR_PANIC();

  if (!check(TokenType::Identifier))
  {
    emit(DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::ExpectedIdentifier)
           .primary(peek().span, "expected identifier here")
           .build());

    return nullptr;
  }

  //
  // consume identifier
  //

  const auto& token = advance();

  if (!validate_identifier(token, "identifier"))
  {
    return nullptr;
  }

  //
  // create node
  //

  auto* node = m_context.make<IdentifierNode>();

  node->name = m_context.intern(token.lexeme);

  node->span = token.span;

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
    case TokenType::KeywordNamespace:
    case TokenType::KeywordMessage:
    case TokenType::KeywordInclude:
    case TokenType::KeywordFetchContent:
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

  auto* left = parse_unary();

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

    auto* right = parse_unary();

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
  // identifier expressions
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
  // strings get a second look — if the lexeme contains `${name}` segments
  // we lift it into an InterpolatedStringNode so BindingPass can validate
  // each referenced name. Plain strings stay LiteralNode.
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
  // scan the post-escape lexeme for `${ident}` segments. We use byte indices
  // inside the lexeme rather than source spans because escapes may have
  // shifted column counts — the token's overall span still covers the literal,
  // which is precise enough for diagnostics on the string as a whole.
  //

  const std::string& text = token.lexeme;

  std::vector<StringSegment> segments;

  std::string buffer;

  bool saw_interpolation = false;

  std::size_t i = 0;

  while (i < text.size())
  {
    if (text[i] == '$' && i + 1 < text.size() && text[i + 1] == '{')
    {
      const std::size_t close = text.find('}', i + 2);

      if (close == std::string::npos)
      {
        //
        // unterminated `${...}` — treat as literal text and let the rest of
        // the file lex/parse so we don't cascade. Diagnostics for malformed
        // interpolations could be added later.
        //

        buffer.append(text, i, std::string::npos);

        i = text.size();

        break;
      }

      const std::string_view name{text.data() + i + 2, close - (i + 2)};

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
      segment.text = std::string(name);
      segment.name = m_context.intern(name);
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
    literal->value = text;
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
      case TokenType::KeywordNamespace:
      case TokenType::KeywordRaw:
      case TokenType::KeywordIf:
      case TokenType::KeywordElse:
      case TokenType::KeywordOption:
      case TokenType::KeywordLet:
      case TokenType::KeywordMessage:
      case TokenType::KeywordInclude:
      case TokenType::KeywordFetchContent:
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
