#pragma once

#include <string>

#include <Melon/AST/ASTVisitor.hpp>
#include <Melon/AST/StatementNode.hpp>
#include <Melon/Support/InternedString.hpp>

namespace Melon
{

//
// `raw cmake { ... }` — verbatim backend syntax, emitted only when the
// selected backend matches `backend_tag`. The code body is dedented at parse
// time; there are no @-directives in v2.
//

struct NativeBlockNode final : StatementNode
{
  InternedString backend_tag;

  std::string code;

  NativeBlockNode() : StatementNode(ASTNodeKind::NativeBlock) {}

  void accept(ASTVisitor& visitor) override { visitor.visit_native_block(*this); }
};

} // namespace Melon
