#pragma once

#include <string>

#include <Melon/AST/ASTVisitor.hpp>
#include <Melon/AST/StatementNode.hpp>

namespace Melon
{

struct ArrayNode;

//
// `install_headers ["include/melon"]` — install header files or directories
// (structure preserved) to the include root.
//

struct InstallHeadersNode final : StatementNode
{
  ArrayNode* files = nullptr;

  InstallHeadersNode() : StatementNode(ASTNodeKind::InstallHeaders) {}

  void accept(ASTVisitor& visitor) override { visitor.visit_install_headers(*this); }
};

//
// `install_data ["docs/melon.1"] dir "share/man/man1"` — install arbitrary
// files; `dir` is relative to the install prefix.
//

struct InstallDataNode final : StatementNode
{
  ArrayNode* files = nullptr;

  std::string dir;

  InstallDataNode() : StatementNode(ASTNodeKind::InstallData) {}

  void accept(ASTVisitor& visitor) override { visitor.visit_install_data(*this); }
};

} // namespace Melon
