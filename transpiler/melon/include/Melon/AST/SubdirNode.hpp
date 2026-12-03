#pragma once

#include <string>

#include <Melon/AST/ASTVisitor.hpp>
#include <Melon/AST/StatementNode.hpp>

namespace Melon
{

//
// `subdir "tests"` — execute <dir>/melon.build at this point, sharing the
// symbol table and configuration context. Paths in the child re-root to the
// child directory; the resulting build graph stays flat.
//

struct SubdirNode final : StatementNode
{
  std::string path;

  SubdirNode() : StatementNode(ASTNodeKind::Subdir) {}

  void accept(ASTVisitor& visitor) override { visitor.visit_subdir(*this); }
};

} // namespace Melon
