#pragma once

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include <Melon/AST/ASTContext.hpp>
#include <Melon/AST/TranslationUnit.hpp>

#include <Melon/Diagnostics/Diagnostic.hpp>
#include <Melon/Diagnostics/SourceManager.hpp>

#include <Melon/Graph/BuildGraph.hpp>
#include <Melon/Graph/GraphContext.hpp>

#include <Melon/Backend/BackendContext.hpp>
#include <Melon/Backend/BackendGraph.hpp>

#include <Melon/Lexer/Token.hpp>

namespace Melon
{

struct SubdirNode;

struct FrontendResult
{
  FrontendResult() : source_manager("", "") {}

  FrontendResult(const FrontendResult&) = delete;

  auto operator=(const FrontendResult&) -> FrontendResult& = delete;

  FrontendResult(FrontendResult&&) noexcept = default;

  auto operator=(FrontendResult&&) noexcept -> FrontendResult& = default;

  //
  // source
  //

  std::string source;

  SourceManager source_manager;

  //
  // directory of this file; children re-root relative paths here.
  //

  std::filesystem::path dir;

  //
  // the subdir statement in the parent file that loaded this one (children
  // only).
  //

  const SubdirNode* via = nullptr;

  //
  // lexer
  //

  std::vector<Token> tokens;

  //
  // ast ownership. Children share the root's ASTContext so interned strings
  // compare across files; only the root's pointer is non-null.
  //

  std::unique_ptr<ASTContext> ast_context;

  TranslationUnit unit;

  //
  // files loaded via subdir, in discovery order.
  //

  std::vector<std::unique_ptr<FrontendResult>> children;

  //
  // diagnostics
  //

  std::vector<Diagnostic> diagnostics;
  std::vector<Diagnostic> semantic_diagnostics;

  //
  // graph
  //

  std::unique_ptr<GraphContext> graph_context;
  BuildGraph                    build_graph;

  //
  // backend graph
  //

  std::unique_ptr<BackendContext> backend_context;
  BackendGraph backend_graph;

  //
  // status
  //

  bool success = false;
};

} // namespace Melon
