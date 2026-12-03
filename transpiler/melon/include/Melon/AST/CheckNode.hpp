#pragma once

#include <Melon/AST/ASTVisitor.hpp>
#include <Melon/AST/ExpressionNode.hpp>
#include <Melon/Support/InternedString.hpp>

namespace Melon
{

//
// `check has_header "unistd.h"` — a boolean feature probe evaluated at
// transpile time by compiling a snippet with the project's toolchain.
// Valid kinds: has_header, has_function, has_flag.
//

struct CheckNode final : ExpressionNode
{
  InternedString check_kind;

  ExpressionNode* argument = nullptr;

  CheckNode() : ExpressionNode(ASTNodeKind::Check) {}

  void accept(ASTVisitor& visitor) override { visitor.visit_check(*this); }
};

} // namespace Melon
