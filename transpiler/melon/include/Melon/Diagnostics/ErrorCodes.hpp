#pragma once

#include <string_view>

namespace Melon
{

//
// Diagnostic categories:
//
// Lxxx -> lexer
// Exxx -> parser
// Sxxx -> semantic
// Txxx -> type system
//

enum class DiagnosticCode
{
  //
  // lexer
  //

  //
  // L001
  //
  // Encountered a character that does not belong
  // to the Melon lexical grammar.
  //
  // Example:
  //
  //   @
  //
  // Usually caused by:
  // - unsupported punctuation
  // - accidental shell syntax
  // - invalid unicode
  //
  UnexpectedCharacter,
  //
  // L002
  //
  // A string literal reached newline or EOF
  // before a terminating quote was found.
  //
  // Example:
  //
  //   \"hello
  //
  UnterminatedString,
  //
  // L003
  //
  // An unsupported escape sequence appeared
  // inside a string literal.
  //
  // Example:
  //
  //   \"\\q\"
  //
  InvalidEscapeSequence,
  //
  // L004
  //
  // Identifier violates lexical identifier rules.
  //
  // Example:
  //
  //   ___
  //
  InvalidIdentifier,
  //
  // L005
  //
  // Integer literal does not fit in a 64-bit signed integer.
  //
  // Example:
  //
  //   99999999999999999999
  //
  IntegerLiteralOutOfRange,

  //
  // parser
  //

  //
  // E001
  //
  // Unexpected token found while parsing
  // a statement or expression.
  //
  UnexpectedToken,
  //
  // E002
  //
  // Parser reached EOF while parsing
  // an incomplete construct.
  //
  UnexpectedEndOfFile,

  //
  // E018
  //
  // Array literal or indexing expression
  // was missing a closing bracket.
  //
  ExpectedClosingBracket,

  //
  // E019
  //
  // Array literal or indexing expression
  // was missing an opening bracket.
  //
  ExpectedOpeningBracket,

  //
  // E003
  //
  // Block construct missing closing brace.
  //
  ExpectedClosingBrace,

  //
  // E005
  //
  // Array elements were not separated
  // by commas.
  //
  ExpectedComma,

  //
  // E006
  //
  // A block-based construct was missing
  // its opening brace.
  //
  ExpectedOpeningBrace,

  //
  // E009
  //
  // Project declaration missing required
  // quoted name string.
  //
  ExpectedProjectName,
  //
  // E010
  //
  // Target declaration missing required
  // quoted name string.
  //
  ExpectedTargetName,
  //
  // E013
  //
  // Parser expected property identifier.
  //
  ExpectedPropertyName,
  //
  // E004
  //
  // Property declaration missing expression.
  //
  // Example:
  //
  //   sources
  //
  ExpectedPropertyValue,

  //
  // E011
  //
  // Parser expected expression grammar.
  //
  ExpectedExpression,
  //
  // E012
  //
  // Parser expected identifier token.
  //
  ExpectedIdentifier,
  //
  // E015
  //
  // Parser expected expression inside array.
  //
  ExpectedArrayElement,
  //
  // E007
  //
  // Parser expected a valid statement.
  //
  ExpectedStatement,
  //
  // E008
  //
  // Parser expected a block construct.
  //
  ExpectedBlock,
  //
  // E016
  //
  // Parser expected valid target declaration.
  //
  ExpectedTargetDeclaration,

  //
  // E014
  //
  // Reserved language keyword used
  // where identifier was expected.
  //
  ReservedKeywordAsIdentifier,

  //
  // E017
  //
  // Extra tokens remained after parsing completed.
  //
  TrailingTokens,

  //
  // E020
  //
  // `include` statement was missing its
  // path expression.
  //
  // Example:
  //
  //   include
  //
  // Usually caused by:
  // - missing path string after the keyword
  // - misuse of `include` as an identifier
  //
  ExpectedIncludePath,

  //
  // E021
  //
  // `fetch_content` declaration was missing
  // its package name identifier.
  //
  // Example:
  //
  //   fetch_content {
  //     url "..."
  //   }
  //
  ExpectedFetchContentName,

  //
  // E022
  //
  // `package` statement was missing its quoted
  // name string.
  //
  // Example:
  //
  //   package
  //
  ExpectedPackageName,

  //
  // semantic
  //

  //
  // S001
  //
  // Multiple targets declared with same name
  // in same semantic scope.
  //
  DuplicateTargetDeclaration,
  //
  // S002
  //
  // Identifier could not be resolved
  // through semantic lookup.
  //
  UnresolvedIdentifier,

  //
  // S003
  //
  // Property name does not exist in the
  // semantic property registry.
  //
  // Example:
  //
  //   sourcess ["main.cpp"]
  //
  // Usually caused by:
  // - misspelled property name
  // - unsupported property
  // - outdated syntax
  //
  UnknownProperty,

  //
  // S004
  //
  // Property value does not satisfy semantic
  // type requirements for the property schema.
  //
  // Example:
  //
  //   sources true
  //
  //   defines [123]
  //
  // Usually caused by:
  // - wrong scalar type
  // - invalid array element type
  // - malformed semantic value
  //
  InvalidPropertyType,

  //
  // S005
  //
  // Array contains multiple incompatible
  // semantic element types.
  //
  // Example:
  //
  //   sources [
  //     "main.cpp",
  //     true
  //   ]
  //
  // Semantic arrays must be homogeneous.
  //
  MixedArrayElementTypes,

  //
  // S006
  //
  // Identifier resolved successfully but
  // refers to an incompatible symbol kind.
  //
  // Example:
  //
  //   depends [sources]
  //
  // where 'sources' is not a target symbol.
  //
  // Usually caused by:
  // - referencing wrong declaration type
  // - invalid dependency target
  // - semantic misuse of identifier
  //
  InvalidIdentifierReference,

  //
  // S007
  //
  // Semantic arrays are not allowed to
  // recursively contain other arrays.
  //
  // Example:
  //
  //   sources [
  //     ["main.cpp"]
  //   ]
  //
  // Nested semantic arrays are currently
  // unsupported by the language model.
  //
  NestedArrayNotAllowed,

  //
  // S008
  //
  // Qualified identifier could not
  // be resolved.
  //
  UnresolvedQualifiedIdentifier,

  //
  // S009
  //
  // Namespace does not exist.
  //
  UnknownNamespace,

  //
  // S010
  //
  // Symbol exists but is not
  // namespace-qualified.
  //
  InvalidQualifiedLookup,

  //
  // S011
  //
  // Duplicate symbol declaration
  // within same scope.
  //
  DuplicateSymbolInScope,

  //
  // graph
  //

  //
  // G001
  //
  // Build target depends on itself directly.
  //
  // Example:
  //
  //   executable "app" {
  //     depends [app]
  //   }
  //
  SelfDependency,

  //
  // G002
  //
  // Cyclic dependency detected in build graph.
  //
  // Example:
  //
  //   app -> core
  //   core -> utils
  //   utils -> app
  //
  CyclicDependency,

  //
  // G003
  //
  // Source file referenced by target
  // does not exist on filesystem.
  //
  MissingSourceFile,

  //
  // G004
  //
  // Duplicate source file detected
  // after path normalization.
  //
  DuplicateSourceFile,

  //
  // G005
  //
  // Include directory referenced by target
  // does not exist.
  //
  InvalidIncludeDirectory,

  //
  // G006
  //
  // A glob pattern in `sources [ ... ]`
  // matched zero files on disk. Warning
  // by default — an empty match may be
  // intentional (e.g. a platform-gated
  // pattern) but is often a typo.
  //
  NoGlobMatch,

  //
  // backend
  //

  //
  // B001
  //
  // Backend target type is unsupported
  // by the selected backend.
  //
  UnsupportedBackendTarget,

  //
  // B002
  //
  // Backend graph entered invalid
  // lowered state.
  //
  InvalidBackendState,

  //
  // B003
  //
  // Backend cannot express a Melon
  // construct. Emitted by backends
  // (e.g. NinjaBackend) when they
  // encounter syntax outside their
  // supported subset. Severity is
  // Warning so the build proceeds —
  // the user sees what was dropped.
  //
  UnsupportedBackendFeature,

  //
  // B004
  //
  // Backend target name violates
  // backend-specific naming rules.
  //
  InvalidBackendTargetName,

  //
  // preprocessor (raw-block directives)
  //

  //
  // P001
  //
  // Encountered an unknown @ directive
  // inside a raw block.
  //
  // Example:
  //
  //   raw {
  //     @NOPE
  //     ...
  //   }
  //
  UnknownRawDirective,

  //
  // P002
  //
  // Raw-block directive argument was
  // missing or malformed.
  //
  // Example:
  //
  //   raw { @WS:abc\n... }
  //   raw { @FORMAT:maybe\n... }
  //
  InvalidRawDirectiveArgument,

  //
  // P003
  //
  // Raw-block directive had no effect
  // (e.g. @WS:N with no following code line,
  // or superseded by a subsequent directive).
  //
  UnusedRawDirective,
};

//
// metadata
//

struct DiagnosticCodeInfo
{
  std::string_view code;

  std::string_view title;

  std::string_view description;
};

//
// lookup
//

[[nodiscard]]
auto diagnostic_code_info(DiagnosticCode code) -> DiagnosticCodeInfo;

} // namespace Melon
