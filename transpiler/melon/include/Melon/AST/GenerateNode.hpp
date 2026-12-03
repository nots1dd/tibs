#pragma once

#include <Melon/AST/ASTVisitor.hpp>
#include <Melon/AST/ExpressionNode.hpp>
#include <Melon/AST/StatementNode.hpp>
#include <Melon/Support/InternedString.hpp>

namespace Melon
{

struct ArrayNode;

//
// `generate parser { inputs [...] outputs [...] command "..." }`
//
// Declares a command edge: concrete inputs, outputs (relative to the build
// directory), and a command string with `${inputs}` / `${outputs[N]}`
// interpolation. The name binds a symbol whose `.outputs` attribute lists
// the output paths for use in `sources`.
//

struct GenerateNode final : StatementNode
{
  InternedString name;

  ArrayNode* inputs = nullptr;

  ArrayNode* outputs = nullptr;

  ExpressionNode* command = nullptr;

  GenerateNode() : StatementNode(ASTNodeKind::Generate) {}

  void accept(ASTVisitor& visitor) override { visitor.visit_generate(*this); }
};

} // namespace Melon
