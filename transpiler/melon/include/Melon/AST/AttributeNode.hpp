#pragma once

#include <vector>

#include <Melon/AST/ASTVisitor.hpp>
#include <Melon/AST/ExpressionNode.hpp>
#include <Melon/Support/InternedString.hpp>

namespace Melon
{

struct Symbol;

//
// dotted attribute read: `host.os`, `compiler.version`, `project.name`,
// `<dep>.found`, `<gen>.outputs`. `parts` always has at least two elements;
// the first names either a builtin namespace (host / compiler / project) or
// a declared dependency / generate symbol.
//

struct AttributeNode final : ExpressionNode
{
  std::vector<InternedString> parts;

  //
  // set by BindingPass when the base resolves to a declared symbol
  // (dependency or generate); null for builtin namespaces.
  //

  Symbol* base_symbol = nullptr;

  AttributeNode() : ExpressionNode(ASTNodeKind::Attribute) {}

  void accept(ASTVisitor& visitor) override { visitor.visit_attribute(*this); }
};

} // namespace Melon
