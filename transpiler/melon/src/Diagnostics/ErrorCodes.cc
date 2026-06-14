#include <Melon/Diagnostics/ErrorCodes.hpp>

namespace Melon
{

auto diagnostic_code_info(DiagnosticCode code) -> DiagnosticCodeInfo
{
  switch (code)
  {
      //
      // lexer
      //

    case DiagnosticCode::UnexpectedCharacter:
      return {.code        = "L001",
              .title       = "unexpected character",
              .description = "encountered a character that is not valid in Melon source"};

    case DiagnosticCode::UnterminatedString:
      return {.code        = "L002",
              .title       = "unterminated string literal",
              .description = "string literal was not properly terminated"};

    case DiagnosticCode::InvalidEscapeSequence:
      return {.code        = "L003",
              .title       = "invalid escape sequence",
              .description = "escape sequence is not supported"};

    case DiagnosticCode::InvalidIdentifier:
      return {.code        = "L004",
              .title       = "invalid identifier",
              .description = "identifier does not satisfy lexical rules"};

    case DiagnosticCode::IntegerLiteralOutOfRange:
      return {.code        = "L005",
              .title       = "integer literal out of range",
              .description = "integer literal does not fit in a 64-bit signed integer"};

      //
      // parser
      //

    case DiagnosticCode::UnexpectedToken:
      return {.code        = "E001",
              .title       = "unexpected token",
              .description = "unexpected token encountered during parsing"};

    case DiagnosticCode::UnexpectedEndOfFile:
      return {.code        = "E002",
              .title       = "unexpected end of file",
              .description = "parser reached end of file unexpectedly"};

    case DiagnosticCode::ExpectedClosingBrace:
      return {.code        = "E003",
              .title       = "expected closing brace",
              .description = "missing closing '}' token"};

    case DiagnosticCode::ExpectedPropertyValue:
      return {.code        = "E004",
              .title       = "expected property value",
              .description = "property declaration requires a value"};

    case DiagnosticCode::ExpectedComma:
      return {.code        = "E005",
              .title       = "expected comma",
              .description = "expected ',' between expressions"};

    case DiagnosticCode::ExpectedOpeningBrace:
      return {.code        = "E006",
              .title       = "expected opening brace",
              .description = "expected '{' to begin block"};

    case DiagnosticCode::ExpectedStatement:
      return {.code        = "E007",
              .title       = "expected statement",
              .description = "expected valid statement syntax"};

    case DiagnosticCode::ExpectedBlock:
      return {.code = "E008", .title = "expected block", .description = "expected block construct"};

    case DiagnosticCode::ExpectedProjectName:
      return {.code        = "E009",
              .title       = "expected project name",
              .description = "project declaration requires a string name"};

    case DiagnosticCode::ExpectedTargetName:
      return {.code        = "E010",
              .title       = "expected target name",
              .description = "target declaration requires a string name"};

    case DiagnosticCode::ExpectedExpression:
      return {.code        = "E011",
              .title       = "expected expression",
              .description = "expected valid expression syntax"};

    case DiagnosticCode::ExpectedIdentifier:
      return {
        .code = "E012", .title = "expected identifier", .description = "expected identifier token"};

    case DiagnosticCode::ExpectedPropertyName:
      return {.code        = "E013",
              .title       = "expected property name",
              .description = "property declaration requires an identifier"};

    case DiagnosticCode::ReservedKeywordAsIdentifier:
      return {.code        = "E014",
              .title       = "reserved keyword used as identifier",
              .description = "language keywords cannot be used as identifiers"};

    case DiagnosticCode::ExpectedArrayElement:
      return {.code        = "E015",
              .title       = "expected array element",
              .description = "array requires valid expressions"};

    case DiagnosticCode::ExpectedTargetDeclaration:
      return {.code        = "E016",
              .title       = "expected target declaration",
              .description = "expected executable/shared/static target declaration"};

    case DiagnosticCode::TrailingTokens:
      return {.code        = "E017",
              .title       = "unexpected trailing tokens",
              .description = "unexpected tokens found after parsing completed"};

    case DiagnosticCode::ExpectedClosingBracket:
      return {.code        = "E018",
              .title       = "expected closing bracket",
              .description = "missing closing ']' token"};

    case DiagnosticCode::ExpectedOpeningBracket:
      return {.code        = "E019",
              .title       = "expected opening bracket",
              .description = "missing opening '[' token"};

    case DiagnosticCode::ExpectedIncludePath:
      return {.code        = "E020",
              .title       = "expected include path",
              .description = "include statement requires a path expression"};

    case DiagnosticCode::ExpectedFetchContentName:
      return {.code        = "E021",
              .title       = "expected fetch_content name",
              .description = "fetch_content declaration requires an identifier name"};

    case DiagnosticCode::ExpectedPackageName:
      return {.code        = "E022",
              .title       = "expected package name",
              .description = "package statement requires a quoted name string"};

      //
      // semantic
      //

    case DiagnosticCode::DuplicateTargetDeclaration:
      return {.code        = "S001",
              .title       = "duplicate target declaration",
              .description = "target name already declared in this scope"};

    case DiagnosticCode::UnresolvedIdentifier:
      return {.code        = "S002",
              .title       = "unresolved identifier",
              .description = "identifier could not be resolved"};

    case DiagnosticCode::UnknownProperty:
      return {.code        = "S003",
              .title       = "unknown property",
              .description = "property is not recognized by the semantic model"};

    case DiagnosticCode::InvalidPropertyType:
      return {.code        = "S004",
              .title       = "invalid property type",
              .description = "property value does not satisfy semantic type requirements"};

    case DiagnosticCode::MixedArrayElementTypes:
      return {.code        = "S005",
              .title       = "mixed array element types",
              .description = "array contains incompatible element types"};

    case DiagnosticCode::InvalidIdentifierReference:
      return {.code        = "S006",
              .title       = "invalid identifier reference",
              .description = "identifier resolves to incompatible symbol kind"};

    case DiagnosticCode::NestedArrayNotAllowed:
      return {.code        = "S007",
              .title       = "nested arrays are not allowed",
              .description = "semantic arrays cannot contain nested arrays"};

    case DiagnosticCode::UnresolvedQualifiedIdentifier:

      return {.code        = "S008",
              .title       = "unresolved qualified identifier",
              .description = "qualified identifier could not be resolved"};

    case DiagnosticCode::UnknownNamespace:
      return {
        .code = "S009", .title = "unknown namespace", .description = "namespace does not exist"};

    case DiagnosticCode::InvalidQualifiedLookup:
      return {.code        = "S010",
              .title       = "invalid qualified lookup",
              .description = "symbol cannot be used as namespace"};

    case DiagnosticCode::DuplicateSymbolInScope:
      return {.code        = "S011",
              .title       = "duplicate symbol in scope",
              .description = "symbol already exists in current scope"};

      //
      // graph
      //

    case DiagnosticCode::SelfDependency:
      return {.code        = "G001",
              .title       = "self dependency detected",
              .description = "build target cannot depend on itself"};

    case DiagnosticCode::CyclicDependency:
      return {.code        = "G002",
              .title       = "cyclic dependency detected",
              .description = "dependency graph contains a cycle"};

    case DiagnosticCode::MissingSourceFile:
      return {.code        = "G003",
              .title       = "missing source file",
              .description = "source file does not exist"};

    case DiagnosticCode::DuplicateSourceFile:
      return {.code        = "G004",
              .title       = "duplicate source file",
              .description = "duplicate source file detected"};

    case DiagnosticCode::InvalidIncludeDirectory:
      return {.code        = "G005",
              .title       = "invalid include directory",
              .description = "include directory does not exist"};

    case DiagnosticCode::NoGlobMatch:
      return {.code        = "G006",
              .title       = "glob pattern matched no files",
              .description = "the source-list pattern matched no files on disk"};

    case DiagnosticCode::UnsupportedBackendTarget:
      return {.code        = "B001",
              .title       = "unsupported backend target",
              .description = "backend does not support this target type"};

    case DiagnosticCode::InvalidBackendState:
      return {.code        = "B002",
              .title       = "invalid backend state",
              .description = "backend lowering produced invalid internal state"};

    case DiagnosticCode::UnsupportedBackendFeature:
      return {.code        = "B003",
              .title       = "unsupported backend feature",
              .description = "the selected backend cannot express this construct"};

    case DiagnosticCode::InvalidBackendTargetName:
      return {.code        = "B004",
              .title       = "invalid backend target name",
              .description = "target name violates backend naming rules"};

      //
      // preprocessor
      //

    case DiagnosticCode::UnknownRawDirective:
      return {.code        = "P001",
              .title       = "unknown raw-block directive",
              .description = "directive name is not recognized by the preprocessor"};

    case DiagnosticCode::InvalidRawDirectiveArgument:
      return {.code        = "P002",
              .title       = "invalid raw-block directive argument",
              .description = "directive argument is missing or malformed"};

    case DiagnosticCode::UnusedRawDirective:
      return {.code        = "P003",
              .title       = "raw-block directive had no effect",
              .description = "directive was superseded or had no following code line"};
  }

  return {
    .code = "UNKNOWN", .title = "unknown diagnostic", .description = "unknown diagnostic code"};
}

} // namespace Melon
