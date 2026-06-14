#include <catch2/catch_test_macros.hpp>

#include <Melon/Diagnostics/ErrorCodes.hpp>
#include <Melon/Support/RawBlockPreprocessor.hpp>

namespace
{

auto run(std::string_view source) -> Melon::RawBlockPreprocessResult
{
  Melon::SourceLocation start{.index = 0, .line = 1, .column = 1};
  return Melon::preprocess_raw_block(source, start);
}

} // namespace

TEST_CASE("@WS:N strips leading whitespace and prepends N spaces")
{
  const std::string_view source = "\n        @WS:2\n        set(FOO bar)\n";

  auto result = run(source);

  REQUIRE(result.diagnostics.empty());
  REQUIRE(result.processed == "\n  set(FOO bar)\n");
}

TEST_CASE("@WS:0 produces a flush-left line")
{
  const std::string_view source = "\n    @WS:0\n        set(X 1)\n";

  auto result = run(source);

  REQUIRE(result.diagnostics.empty());
  REQUIRE(result.processed == "\nset(X 1)\n");
}

TEST_CASE("@WS is sticky - applies to every subsequent code line")
{
  const std::string_view source =
    "\n    @WS:2\n        set(A 1)\n        set(B 2)\n        set(C 3)\n";

  auto result = run(source);

  REQUIRE(result.diagnostics.empty());
  REQUIRE(result.processed == "\n  set(A 1)\n  set(B 2)\n  set(C 3)\n");
}

TEST_CASE("@WS:off clears the sticky indent and following lines pass through verbatim")
{
  const std::string_view source =
    "\n    @WS:2\n        set(A 1)\n    @WS:off\n        set(B 2)\n";

  auto result = run(source);

  REQUIRE(result.diagnostics.empty());
  REQUIRE(result.processed == "\n  set(A 1)\n        set(B 2)\n");
}

TEST_CASE("@WS transitions from one indent value to another mid-block")
{
  const std::string_view source =
    "\n    @WS:2\n        set(A 1)\n    @WS:4\n        set(B 2)\n        set(C 3)\n";

  auto result = run(source);

  REQUIRE(result.diagnostics.empty());
  REQUIRE(result.processed == "\n  set(A 1)\n    set(B 2)\n    set(C 3)\n");
}

TEST_CASE("back-to-back @WS directives warn that the first had no effect")
{
  const std::string_view source = "\n    @WS:2\n    @WS:4\n        set(X 1)\n";

  auto result = run(source);

  REQUIRE(result.processed == "\n    set(X 1)\n");
  REQUIRE(result.diagnostics.size() == 1);
  REQUIRE(result.diagnostics[0].severity == Melon::DiagnosticSeverity::Warning);
  REQUIRE(result.diagnostics[0].code == Melon::DiagnosticCode::UnusedRawDirective);
}

TEST_CASE("@WS:off after an unused @WS:N still warns about the unused directive")
{
  const std::string_view source = "\n    @WS:2\n    @WS:off\n        set(X 1)\n";

  auto result = run(source);

  REQUIRE(result.processed == "\n        set(X 1)\n");
  REQUIRE(result.diagnostics.size() == 1);
  REQUIRE(result.diagnostics[0].code == Melon::DiagnosticCode::UnusedRawDirective);
}

TEST_CASE("@FORMAT:on and @FORMAT:off emit cmake-format sentinels")
{
  const std::string_view source =
    "\n    @FORMAT:off\n    set(messy   thing)\n    @FORMAT:on\n";

  auto result = run(source);

  REQUIRE(result.diagnostics.empty());
  REQUIRE(result.processed ==
          "\n# cmake-format: off\n    set(messy   thing)\n# cmake-format: on\n");
}

TEST_CASE("@LINT:disable rule emits cmake-lint sentinel")
{
  const std::string_view source = "\n    @LINT:disable C0301\n    set(X 1)\n";

  auto result = run(source);

  REQUIRE(result.diagnostics.empty());
  REQUIRE(result.processed == "\n# cmake-lint: disable=C0301\n    set(X 1)\n");
}

TEST_CASE("@FORMAT and @LINT do not reset the active @WS state")
{
  const std::string_view source =
    "\n    @WS:2\n    @FORMAT:off\n        set(A 1)\n    @LINT:disable foo\n        set(B 2)\n";

  auto result = run(source);

  REQUIRE(result.diagnostics.empty());
  REQUIRE(
    result.processed ==
    "\n# cmake-format: off\n  set(A 1)\n# cmake-lint: disable=foo\n  set(B 2)\n");
}

TEST_CASE("unknown directive name produces an error and leaves the line intact")
{
  const std::string_view source = "\n    @NOPE\n    set(X 1)\n";

  auto result = run(source);

  REQUIRE(result.processed == "\n    @NOPE\n    set(X 1)\n");
  REQUIRE(result.diagnostics.size() == 1);
  REQUIRE(result.diagnostics[0].severity == Melon::DiagnosticSeverity::Error);
  REQUIRE(result.diagnostics[0].code == Melon::DiagnosticCode::UnknownRawDirective);
}

TEST_CASE("unknown directive close to a known one suggests it via string distance")
{
  const std::string_view source = "\n    @WSS:2\n    set(X 1)\n";

  auto result = run(source);

  REQUIRE(result.diagnostics.size() == 1);
  REQUIRE(result.diagnostics[0].code == Melon::DiagnosticCode::UnknownRawDirective);
  REQUIRE(result.diagnostics[0].help.has_value());
  REQUIRE(result.diagnostics[0].help->find("@WS") != std::string::npos);
}

TEST_CASE("unknown directive far from any known one falls back to the supported list")
{
  const std::string_view source = "\n    @TOTALLY_UNRELATED\n    set(X 1)\n";

  auto result = run(source);

  REQUIRE(result.diagnostics.size() == 1);
  REQUIRE(result.diagnostics[0].code == Melon::DiagnosticCode::UnknownRawDirective);
  REQUIRE(result.diagnostics[0].help.has_value());
  REQUIRE(result.diagnostics[0].help->find("supported") != std::string::npos);
}

TEST_CASE("@WS with malformed integer argument produces an error")
{
  const std::string_view source = "\n    @WS:abc\n    set(X 1)\n";

  auto result = run(source);

  REQUIRE(result.diagnostics.size() == 1);
  REQUIRE(result.diagnostics[0].code == Melon::DiagnosticCode::InvalidRawDirectiveArgument);
}

TEST_CASE("@FORMAT with bad argument produces an error")
{
  const std::string_view source = "\n    @FORMAT:maybe\n";

  auto result = run(source);

  REQUIRE(result.diagnostics.size() == 1);
  REQUIRE(result.diagnostics[0].code == Melon::DiagnosticCode::InvalidRawDirectiveArgument);
}

TEST_CASE("@LINT without disable verb produces an error")
{
  const std::string_view source = "\n    @LINT:enable C0301\n";

  auto result = run(source);

  REQUIRE(result.diagnostics.size() == 1);
  REQUIRE(result.diagnostics[0].code == Melon::DiagnosticCode::InvalidRawDirectiveArgument);
}

TEST_CASE("trailing @WS with no following code line emits an unused-directive warning")
{
  const std::string_view source = "\n    @WS:4\n";

  auto result = run(source);

  REQUIRE(result.processed == "\n");
  REQUIRE(result.diagnostics.size() == 1);
  REQUIRE(result.diagnostics[0].severity == Melon::DiagnosticSeverity::Warning);
  REQUIRE(result.diagnostics[0].code == Melon::DiagnosticCode::UnusedRawDirective);
}

TEST_CASE("blank line between @WS and code does not consume the directive")
{
  const std::string_view source = "\n    @WS:2\n\n        set(X 1)\n";

  auto result = run(source);

  REQUIRE(result.diagnostics.empty());
  REQUIRE(result.processed == "\n\n  set(X 1)\n");
}

TEST_CASE("plain raw block with no directives passes through unchanged")
{
  const std::string_view source = "\n    set(A 1)\n    set(B 2)\n";

  auto result = run(source);

  REQUIRE(result.diagnostics.empty());
  REQUIRE(result.processed == source);
}
