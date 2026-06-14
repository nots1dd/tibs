#pragma once

#include <Melon/CLI/FrontendResult.hpp>

namespace Melon
{

class FrontendPipeline
{
public:
  //
  // lexer stage
  //

  [[nodiscard]]
  static auto lex(const std::string& filepath) -> FrontendResult;

  //
  // parser stage
  //

  [[nodiscard]]
  static auto parse(const std::string& filepath) -> FrontendResult;

  //
  // semantic stage
  //

  [[nodiscard]]
  static auto analyze(FrontendResult result) -> FrontendResult;

  [[nodiscard]]
  static auto analyze_source(std::string filename, const std::string& source) -> FrontendResult;

  //
  // graph stage
  //

  [[nodiscard]]
  static auto graph(FrontendResult result) -> FrontendResult;

  [[nodiscard]]
  static auto graph_source(std::string filename, const std::string& source) -> FrontendResult;

  //
  // backend stage. The `backend_name` selects which validation passes run
  // (each backend has its own constraint set — see docs/Backends.md). The
  // default matches the pre-Ninja behaviour callers relied on.
  //

  [[nodiscard]]
  static auto backend(FrontendResult result, const std::string& backend_name = "cmake")
    -> FrontendResult;

  [[nodiscard]]
  static auto backend_source(std::string filename, const std::string& source,
                             const std::string& backend_name = "cmake") -> FrontendResult;
};

} // namespace Melon
