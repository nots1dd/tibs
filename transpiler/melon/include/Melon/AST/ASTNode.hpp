#pragma once

#include <cstdint>

#include <Melon/Lexer/SourceSpan.hpp>
#include <vector>

namespace Melon
{

enum class ASTNodeKind
{
  //
  // statements
  //

  Project,
  Target,
  Property,
  NativeBlock,
  Option,
  Variable,
  Message,
  Conditional,
  Dependency,
  Generate,
  Test,
  Subdir,
  InstallHeaders,
  InstallData,

  //
  // expressions
  //

  Literal,
  InterpolatedString,
  Array,
  Identifier,
  Attribute,
  Check,
  UnaryOp,
  BinaryOp
};

template<typename T>
using NodeList = std::vector<T*>;

class ASTVisitor;

struct ASTNode
{
  ASTNodeKind kind;

  SourceSpan span;

  uint64_t node_id = 0;

  explicit ASTNode(ASTNodeKind nodeKind)

      : kind(nodeKind)
  {
  }

  virtual ~ASTNode() = default;

  virtual void accept(ASTVisitor& visitor) = 0;
};

} // namespace Melon
