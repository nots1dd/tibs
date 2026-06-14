#pragma once

#include <Melon/AST/ASTVisitor.hpp>
#include <Melon/AST/StatementNode.hpp>
#include <Melon/Support/InternedString.hpp>

namespace Melon
{

//
// `package "fmt"` — declares an external dependency resolved by the build
// backend at configure time. The CMake backend lowers this to a single
// `find_package(<name> REQUIRED)` call. Optional packages, components, and
// version constraints are reserved for a future block-form spelling.
//
struct PackageNode final : StatementNode
{
  InternedString name;

  PackageNode() : StatementNode(ASTNodeKind::Package) {}

  void accept(ASTVisitor& visitor) override { visitor.visit_package(*this); }
};

} // namespace Melon
