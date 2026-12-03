#pragma once

#include <optional>
#include <string>
#include <vector>

#include <Melon/AST/ASTVisitor.hpp>
#include <Melon/AST/StatementNode.hpp>
#include <Melon/Lexer/SourceSpan.hpp>
#include <Melon/Support/InternedString.hpp>

namespace Melon
{

//
// acquisition spec for `dependency "x" { fetch { ... } }`. Exactly one of
// `git` / `url` is set; `tag` accompanies git, `hash` accompanies url.
//

struct FetchSpec
{
  std::string git;

  std::string url;

  std::string tag;

  std::string hash;

  SourceSpan span;
};

//
// `dependency "fmt" { version ">=9" components [...] links [...] required false }`
//
// Declares an external dependency and binds `symbol_name` (the package name
// lowercased) so it can be referenced in `deps` and as `<name>.found`.
//

struct DependencyNode final : StatementNode
{
  InternedString symbol_name;

  std::string package;

  std::optional<std::string> version_constraint;

  std::vector<std::string> components;

  std::vector<std::string> links;

  bool required = true;

  std::optional<FetchSpec> fetch;

  DependencyNode() : StatementNode(ASTNodeKind::Dependency) {}

  void accept(ASTVisitor& visitor) override { visitor.visit_dependency(*this); }
};

} // namespace Melon
