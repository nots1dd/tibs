#pragma once

#include <string>

#include <Melon/AST/ASTVisitor.hpp>
#include <Melon/AST/StatementNode.hpp>

namespace Melon
{

struct NativeBlockNode final : StatementNode
{
  std::string code;

  NativeBlockNode() : StatementNode(ASTNodeKind::NativeBlock) {}

  void accept(ASTVisitor& visitor) override { visitor.visit_native_block(*this); }
};

} // namespace Melon
