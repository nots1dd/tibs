#include <catch2/catch_test_macros.hpp>

#include <Melon/Diagnostics/Diagnostic.hpp>
#include <Melon/Diagnostics/DiagnosticFilter.hpp>

namespace
{

auto make(Melon::DiagnosticSeverity severity, Melon::DiagnosticCode code) -> Melon::Diagnostic
{
  Melon::Diagnostic diagnostic;

  diagnostic.severity = severity;

  diagnostic.code = code;

  return diagnostic;
}

} // namespace

TEST_CASE("parse_code accepts well-known codes")
{
  REQUIRE(Melon::DiagnosticFilter::parse_code("S002") ==
          Melon::DiagnosticCode::UnresolvedIdentifier);

  REQUIRE(Melon::DiagnosticFilter::parse_code("B003") ==
          Melon::DiagnosticCode::UnsupportedBackendFeature);

  //
  // case-insensitive — the user can type s002.
  //

  REQUIRE(Melon::DiagnosticFilter::parse_code("s002") ==
          Melon::DiagnosticCode::UnresolvedIdentifier);
}

TEST_CASE("parse_code returns nullopt for unknown codes")
{
  REQUIRE_FALSE(Melon::DiagnosticFilter::parse_code("Z999").has_value());

  REQUIRE_FALSE(Melon::DiagnosticFilter::parse_code("").has_value());

  REQUIRE_FALSE(Melon::DiagnosticFilter::parse_code("random text").has_value());
}

TEST_CASE("default filter renders every diagnostic at its declared severity")
{
  Melon::DiagnosticFilter filter;

  const auto warning = make(Melon::DiagnosticSeverity::Warning,
                            Melon::DiagnosticCode::UnresolvedIdentifier);

  const auto error = make(Melon::DiagnosticSeverity::Error,
                          Melon::DiagnosticCode::UnresolvedIdentifier);

  REQUIRE(filter.effective(warning) == Melon::DiagnosticSeverity::Warning);
  REQUIRE(filter.effective(error) == Melon::DiagnosticSeverity::Error);
}

TEST_CASE("suppress drops a diagnostic by code regardless of severity")
{
  Melon::DiagnosticFilter filter;

  filter.suppressed.insert(Melon::DiagnosticCode::UnresolvedIdentifier);

  const auto warning = make(Melon::DiagnosticSeverity::Warning,
                            Melon::DiagnosticCode::UnresolvedIdentifier);

  const auto error = make(Melon::DiagnosticSeverity::Error,
                          Melon::DiagnosticCode::UnresolvedIdentifier);

  const auto other = make(Melon::DiagnosticSeverity::Error,
                          Melon::DiagnosticCode::UnknownProperty);

  REQUIRE_FALSE(filter.effective(warning).has_value());
  REQUIRE_FALSE(filter.effective(error).has_value());

  //
  // unaffected codes still come through.
  //

  REQUIRE(filter.effective(other) == Melon::DiagnosticSeverity::Error);
}

TEST_CASE("hide_warnings silences warnings without touching errors or notes")
{
  Melon::DiagnosticFilter filter;

  filter.hide_warnings = true;

  const auto warning = make(Melon::DiagnosticSeverity::Warning,
                            Melon::DiagnosticCode::UnresolvedIdentifier);

  const auto error = make(Melon::DiagnosticSeverity::Error,
                          Melon::DiagnosticCode::UnknownProperty);

  const auto note = make(Melon::DiagnosticSeverity::Note,
                         Melon::DiagnosticCode::ToolchainUnavailable);

  REQUIRE_FALSE(filter.effective(warning).has_value());
  REQUIRE(filter.effective(error) == Melon::DiagnosticSeverity::Error);
  REQUIRE(filter.effective(note) == Melon::DiagnosticSeverity::Note);
}

TEST_CASE("hide_notes silences notes only")
{
  Melon::DiagnosticFilter filter;

  filter.hide_notes = true;

  const auto note = make(Melon::DiagnosticSeverity::Note,
                         Melon::DiagnosticCode::ToolchainUnavailable);

  const auto warning = make(Melon::DiagnosticSeverity::Warning,
                            Melon::DiagnosticCode::UnresolvedIdentifier);

  REQUIRE_FALSE(filter.effective(note).has_value());
  REQUIRE(filter.effective(warning) == Melon::DiagnosticSeverity::Warning);
}

TEST_CASE("warnings_as_errors upgrades Warning to Error")
{
  Melon::DiagnosticFilter filter;

  filter.warnings_as_errors = true;

  const auto warning = make(Melon::DiagnosticSeverity::Warning,
                            Melon::DiagnosticCode::UnresolvedIdentifier);

  const auto note = make(Melon::DiagnosticSeverity::Note,
                         Melon::DiagnosticCode::ToolchainUnavailable);

  REQUIRE(filter.effective(warning) == Melon::DiagnosticSeverity::Error);

  //
  // notes stay notes — -Werror only affects warnings.
  //

  REQUIRE(filter.effective(note) == Melon::DiagnosticSeverity::Note);
}

TEST_CASE("suppress wins over warnings_as_errors")
{
  Melon::DiagnosticFilter filter;

  filter.warnings_as_errors = true;

  filter.suppressed.insert(Melon::DiagnosticCode::UnresolvedIdentifier);

  const auto warning = make(Melon::DiagnosticSeverity::Warning,
                            Melon::DiagnosticCode::UnresolvedIdentifier);

  //
  // an upgraded warning would have been an error, but suppression silences
  // it first; the diagnostic disappears.
  //

  REQUIRE_FALSE(filter.effective(warning).has_value());
}
