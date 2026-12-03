#pragma once

#include <string>
#include <vector>

#include <Melon/AST/ASTContext.hpp>
#include <Melon/AST/ArrayNode.hpp>
#include <Melon/AST/AttributeNode.hpp>
#include <Melon/AST/BinaryOpNode.hpp>
#include <Melon/AST/DeclarationNodes.hpp>
#include <Melon/AST/CheckNode.hpp>
#include <Melon/AST/DependencyNode.hpp>
#include <Melon/AST/GenerateNode.hpp>
#include <Melon/AST/InstallNodes.hpp>
#include <Melon/AST/InterpolatedStringNode.hpp>
#include <Melon/AST/LiteralNode.hpp>
#include <Melon/AST/NativeBlockNode.hpp>
#include <Melon/AST/ProjectNode.hpp>
#include <Melon/AST/PropertyNode.hpp>
#include <Melon/AST/SubdirNode.hpp>
#include <Melon/AST/TargetNode.hpp>
#include <Melon/AST/TestNode.hpp>
#include <Melon/AST/TranslationUnit.hpp>
#include <Melon/AST/UnaryOpNode.hpp>

#include <Melon/Diagnostics/Diagnostic.hpp>

#include <Melon/Lexer/Token.hpp>
#include <Melon/Lexer/TokenType.hpp>

namespace Melon
{

class Parser
{
public:
  explicit Parser(ASTContext& context, std::vector<Token> tokens);

  auto parse() -> TranslationUnit;

  [[nodiscard]] auto diagnostics() const -> const std::vector<Diagnostic>&;

private:
  auto parse_statement() -> StatementNode*;
  auto parse_project() -> ProjectNode*;
  auto parse_target() -> TargetNode*;
  auto parse_block() -> NodeList<StatementNode>;

  auto parse_property() -> PropertyNode*;
  auto parse_native_block() -> NativeBlockNode*;
  auto parse_option() -> OptionNode*;
  auto parse_variable() -> VariableNode*;
  auto parse_message() -> MessageNode*;
  auto parse_conditional() -> ConditionalNode*;
  auto parse_dependency() -> DependencyNode*;
  auto parse_generate() -> GenerateNode*;
  auto parse_test() -> TestNode*;
  auto parse_subdir() -> SubdirNode*;
  auto parse_install_headers() -> InstallHeadersNode*;
  auto parse_install_data() -> InstallDataNode*;
  auto parse_expression() -> ExpressionNode*;

  //
  // precedence-climbing chain for expressions. Lowest binding strength at
  // the top; each level falls through to the next when no matching operator
  // is present. Atoms (literals, identifiers, attributes, checks,
  // parenthesised expressions, arrays) live at the bottom of the stack.
  //
  auto parse_logical_or() -> ExpressionNode*;
  auto parse_logical_and() -> ExpressionNode*;
  auto parse_equality() -> ExpressionNode*;
  auto parse_comparison() -> ExpressionNode*;
  auto parse_concat() -> ExpressionNode*;
  auto parse_unary() -> ExpressionNode*;
  auto parse_primary() -> ExpressionNode*;

  auto parse_array() -> ArrayNode*;
  auto parse_check_expression() -> CheckNode*;

  //
  // parse_literal handles non-string scalars and plain string literals.
  // build_string_expression turns a String token into either a LiteralNode
  // or an InterpolatedStringNode depending on whether the lexeme contains
  // unescaped `${...}` segments.
  //
  auto parse_literal() -> ExpressionNode*;

  auto build_string_expression(const Token& token) -> ExpressionNode*;
  auto parse_identifier_expression() -> ExpressionNode*;
  auto validate_identifier(const Token& token, const std::string& context) -> bool;

  //
  // helpers for the typed bodies of dependency/generate/test blocks.
  //
  auto parse_string_literal_array(std::vector<std::string>& out) -> bool;
  auto parse_fetch_body(FetchSpec& spec) -> bool;

  [[nodiscard]] auto is_at_end() const -> bool;

  [[nodiscard]] auto peek(size_t offset = 0) const -> const Token&;

  [[nodiscard]] auto previous() const -> const Token&;

  auto advance() -> const Token&;

  [[nodiscard]] auto check(TokenType type) const -> bool;

  auto match(TokenType type) -> bool;


  void emit(Diagnostic diagnostic);

  auto recover() -> void;

  // synchronize all errors into one pass
  // (to avoid cascading)
  void synchronize();

private:
  ASTContext&        m_context;
  std::vector<Token> m_tokens;

  size_t m_current = 0;

  bool m_panic_mode = false;

  std::vector<Diagnostic> m_diagnostics;
};

} // namespace Melon
