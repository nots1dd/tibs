#pragma once

#include <string>
#include <vector>

#include <Melon/AST/ASTVisitor.hpp>
#include <Melon/AST/ExpressionNode.hpp>
#include <Melon/Lexer/SourceSpan.hpp>

namespace Melon
{

//
// One segment of an interpolated string literal. Segments alternate (roughly)
// between literal text and `${path}` interpolations as they appeared in the
// source. Interpolation segments carry the raw dotted path text (e.g.
// `host.os`, `parser.outputs[0]`); the configure step parses and resolves
// them. The `span` on an interpolation segment covers `${...}` so
// diagnostics can pin to the right glyph range.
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
  // for Interpolation: the raw path between `${` and `}` (e.g. "host.os").
  //

  std::string text;

  SourceSpan span;
};

struct InterpolatedStringNode final : ExpressionNode
{
  std::vector<StringSegment> segments;

  InterpolatedStringNode() : ExpressionNode(ASTNodeKind::InterpolatedString) {}

  void accept(ASTVisitor& visitor) override { visitor.visit_interpolated_string(*this); }
};

} // namespace Melon
