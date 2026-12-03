#pragma once

#include <Melon/CLI/FrontendResult.hpp>
#include <Melon/Eval/ConfigContext.hpp>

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
  // parser stage. Also discovers subdir statements and parses child files
  // (recursively) into result.children.
  //

  [[nodiscard]]
  static auto parse(const std::string& filepath) -> FrontendResult;

  //
  // semantic stage — runs over the root unit and every subdir child.
  //

  [[nodiscard]]
  static auto analyze(FrontendResult result) -> FrontendResult;

  [[nodiscard]]
  static auto analyze_source(std::string filename, const std::string& source) -> FrontendResult;

  //
  // configure + graph stage. The configure settings carry -D option
  // overrides and host/compiler overrides.
  //

  [[nodiscard]]
  static auto graph(FrontendResult result, const ConfigureSettings& settings = {}) -> FrontendResult;

  [[nodiscard]]
  static auto graph_source(std::string filename, const std::string& source,
                           const ConfigureSettings& settings = {}) -> FrontendResult;

  //
  // backend stage. The `backend_name` selects which validation passes run
  // (each backend has its own constraint set — see docs/Backends.md).
  //

  [[nodiscard]]
  static auto backend(FrontendResult result, const std::string& backend_name = "cmake",
                      const ConfigureSettings& settings = {}) -> FrontendResult;

  [[nodiscard]]
  static auto backend_source(std::string filename, const std::string& source,
                             const std::string& backend_name = "cmake",
                             const ConfigureSettings& settings = {}) -> FrontendResult;
};

} // namespace Melon
