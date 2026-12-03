#include <Melon/Diagnostics/DiagnosticFilter.hpp>

#include <algorithm>
#include <array>
#include <cctype>

namespace Melon
{

namespace
{

//
// authoritative list of every DiagnosticCode the language knows about. Used
// by parse_code (string → enum) and any future "list all codes" UI. Keep
// this in sync with ErrorCodes.hpp / ErrorCodes.cc — the unit tests exercise
// every entry via diagnostic_code_info, so a missing one shows up there too.
//

constexpr std::array kAllCodes{
  DiagnosticCode::UnexpectedCharacter,
  DiagnosticCode::UnterminatedString,
  DiagnosticCode::InvalidEscapeSequence,
  DiagnosticCode::InvalidIdentifier,
  DiagnosticCode::IntegerLiteralOutOfRange,

  DiagnosticCode::UnexpectedToken,
  DiagnosticCode::UnexpectedEndOfFile,
  DiagnosticCode::ExpectedClosingBracket,
  DiagnosticCode::ExpectedOpeningBracket,
  DiagnosticCode::ExpectedClosingBrace,
  DiagnosticCode::ExpectedComma,
  DiagnosticCode::ExpectedOpeningBrace,
  DiagnosticCode::ExpectedProjectName,
  DiagnosticCode::ExpectedTargetName,
  DiagnosticCode::ExpectedPropertyName,
  DiagnosticCode::ExpectedPropertyValue,
  DiagnosticCode::ExpectedExpression,
  DiagnosticCode::ExpectedIdentifier,
  DiagnosticCode::ExpectedArrayElement,
  DiagnosticCode::ExpectedStatement,
  DiagnosticCode::ExpectedBlock,
  DiagnosticCode::ExpectedTargetDeclaration,
  DiagnosticCode::ReservedKeywordAsIdentifier,
  DiagnosticCode::TrailingTokens,
  DiagnosticCode::ExpectedBackendTag,
  DiagnosticCode::ExpectedDependencyName,
  DiagnosticCode::UnknownBlockKey,
  DiagnosticCode::ExpectedOptionType,
  DiagnosticCode::ExpectedLiteral,
  DiagnosticCode::ExpectedTestName,
  DiagnosticCode::ExpectedSubdirPath,
  DiagnosticCode::ExpectedInstallDir,

  DiagnosticCode::DuplicateTargetDeclaration,
  DiagnosticCode::UnresolvedIdentifier,
  DiagnosticCode::UnknownProperty,
  DiagnosticCode::InvalidPropertyType,
  DiagnosticCode::MixedArrayElementTypes,
  DiagnosticCode::InvalidIdentifierReference,
  DiagnosticCode::NestedArrayNotAllowed,
  DiagnosticCode::DuplicateSymbolInScope,
  DiagnosticCode::OptionTypeMismatch,
  DiagnosticCode::InvalidChoiceDefault,
  DiagnosticCode::InvalidConcatOperands,
  DiagnosticCode::ComparisonTypeMismatch,
  DiagnosticCode::UnknownAttribute,
  DiagnosticCode::UnknownCheckKind,
  DiagnosticCode::InterfaceTargetSources,
  DiagnosticCode::InvalidExpressionType,
  DiagnosticCode::ProjectFileStructure,

  DiagnosticCode::SelfDependency,
  DiagnosticCode::CyclicDependency,
  DiagnosticCode::MissingSourceFile,
  DiagnosticCode::DuplicateSourceFile,
  DiagnosticCode::InvalidIncludeDirectory,
  DiagnosticCode::NoGlobMatch,
  DiagnosticCode::FetchFailed,
  DiagnosticCode::DependencyVersionMismatch,
  DiagnosticCode::SubdirNotFound,
  DiagnosticCode::SubdirCycle,

  DiagnosticCode::UnsupportedBackendTarget,
  DiagnosticCode::InvalidBackendState,
  DiagnosticCode::UnsupportedBackendFeature,
  DiagnosticCode::InvalidBackendTargetName,
  DiagnosticCode::DependencyUnavailable,

  DiagnosticCode::ToolchainUnavailable,
  DiagnosticCode::UnknownOptionOverride,
  DiagnosticCode::OptionOverrideTypeMismatch,
  DiagnosticCode::ValueNotYetDeclared,
};

auto to_upper_copy(std::string_view text) -> std::string
{
  std::string result;

  result.reserve(text.size());

  for (char c : text)
  {
    result.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(c))));
  }

  return result;
}

} // namespace

auto DiagnosticFilter::parse_code(std::string_view text) -> std::optional<DiagnosticCode>
{
  if (text.empty())
  {
    return std::nullopt;
  }

  const auto needle = to_upper_copy(text);

  for (auto code : kAllCodes)
  {
    if (diagnostic_code_info(code).code == needle)
    {
      return code;
    }
  }

  return std::nullopt;
}

auto DiagnosticFilter::effective(const Diagnostic& diagnostic) const
  -> std::optional<DiagnosticSeverity>
{
  //
  // code-level suppression wins regardless of severity. This lets the user
  // pin-silence a specific class of warning (e.g. --suppress S002) without
  // touching the warning system as a whole.
  //

  if (suppressed.contains(diagnostic.code))
  {
    return std::nullopt;
  }

  auto severity = diagnostic.severity;

  if (severity == DiagnosticSeverity::Note && hide_notes)
  {
    return std::nullopt;
  }

  if (severity == DiagnosticSeverity::Warning)
  {
    if (hide_warnings)
    {
      return std::nullopt;
    }

    if (warnings_as_errors)
    {
      severity = DiagnosticSeverity::Error;
    }
  }

  return severity;
}

} // namespace Melon
