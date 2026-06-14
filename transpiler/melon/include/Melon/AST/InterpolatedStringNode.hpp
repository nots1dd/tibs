#pragma once

#include <string>
#include <vector>

#include <Melon/AST/ASTVisitor.hpp>
#include <Melon/AST/ExpressionNode.hpp>
#include <Melon/Lexer/SourceSpan.hpp>
#include <Melon/Sema/Symbol.hpp>
#include <Melon/Support/InternedString.hpp>

namespace Melon
{

//
// One segment of an interpolated string literal. Segments alternate (roughly)
// between literal text and `${name}` interpolations as they appeared in the
// source. The `span` on an interpolation segment covers `${...}` so the
// suggestion engine and BindingPass can pin diagnostics to the right glyph
// range when an identifier is unresolved.
//

enum class StringSegmentKind
{
  Literal,
  Interpolation,
};

struct StringSegment
{
  StringSegmentKind kind = StringSegmentKind::Literal;

  //
  // for Literal:       the raw text (post escape processing).
  // for Interpolation: the bare identifier name (the bytes between `${` and `}`).
  //

  std::string text;

  //
  // populated for Interpolation segments only:
  // - `name` is the interned identifier so BindingPass can lookup once.
  // - `symbol`/`resolved_kind` are set by BindingPass after successful resolution.
  // - `span` covers the entire `${...}` glyph range in the source for diagnostics.
  //

  InternedString name;

  Symbol*    symbol        = nullptr;

  SymbolKind resolved_kind = SymbolKind::Project;

  SourceSpan span;
};

struct InterpolatedStringNode final : ExpressionNode
{
  std::vector<StringSegment> segments;

  InterpolatedStringNode() : ExpressionNode(ASTNodeKind::InterpolatedString) {}

  void accept(ASTVisitor& visitor) override { visitor.visit_interpolated_string(*this); }
};

} // namespace Melon
