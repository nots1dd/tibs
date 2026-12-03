#pragma once

#include <cstdint>
#include <optional>

#include <Melon/AST/ASTVisitor.hpp>
#include <Melon/AST/StatementNode.hpp>
#include <Melon/Support/InternedString.hpp>

namespace Melon
{

struct ArrayNode;
struct IdentifierNode;

//
// `test "lexer" { run lexer_tests  args ["--verbose"]  timeout 30 }`
//
// Registers a test with the backend's test runner. `run` names an
// executable target declared in the same project.
//

struct TestNode final : StatementNode
{
  InternedString name;

  IdentifierNode* run_target = nullptr;

  ArrayNode* args = nullptr;

  std::optional<std::int64_t> timeout;

  TestNode() : StatementNode(ASTNodeKind::Test) {}

  void accept(ASTVisitor& visitor) override { visitor.visit_test(*this); }
};

} // namespace Melon
