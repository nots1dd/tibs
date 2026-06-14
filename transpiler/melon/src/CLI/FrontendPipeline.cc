#include <Melon/Backend/BackendContext.hpp>
#include <Melon/Backend/BackendLoweringPass.hpp>
#include <Melon/Backend/BackendValidationPassManager.hpp>
#include <Melon/Backend/Passes/CMakeValidationPass.hpp>
#include <Melon/Backend/Passes/NinjaValidationPass.hpp>
#include <Melon/CLI/FileUtils.hpp>
#include <Melon/CLI/FrontendPipeline.hpp>
#include <Melon/Graph/GraphValidationManager.hpp>
#include <Melon/Graph/Passes/CycleDetectionPass.hpp>
#include <Melon/Graph/Passes/FilesystemValidationPass.hpp>
#include <Melon/Graph/Passes/GlobExpansionPass.hpp>
#include <Melon/Graph/Passes/GraphNormalizationPass.hpp>
#include <Melon/Graph/Passes/SelfDependencyPass.hpp>
#include <Melon/Lexer/Lexer.hpp>
#include <Melon/Parser/Parser.hpp>
#include <Melon/Sema/BuiltinProperties.hpp>
#include <Melon/Sema/Passes/BindingPass.hpp>
#include <Melon/Sema/Passes/DeclarationPass.hpp>
#include <Melon/Sema/Passes/GraphLoweringPass.hpp>
#include <Melon/Sema/Passes/PropertyValidationPass.hpp>
#include <Melon/Sema/SemanticContext.hpp>
#include <Melon/Sema/SemanticPassManager.hpp>
#include <Melon/Support/PipelineProfiler.hpp>

namespace Melon
{

namespace
{

//
// `success` rides only on error-class diagnostics. Warnings (e.g. unresolved
// interpolation names that probably refer to a CMake variable) print but do
// not abort the pipeline.
//

auto has_errors(const std::vector<Diagnostic>& diagnostics) -> bool
{
  for (const auto& diagnostic : diagnostics)
  {
    if (diagnostic.severity == DiagnosticSeverity::Error ||
        diagnostic.severity == DiagnosticSeverity::Fatal)
    {
      return true;
    }
  }

  return false;
}

} // namespace

auto FrontendPipeline::lex(const std::string& filepath) -> FrontendResult
{
  auto _stage = PipelineProfiler::instance().scope("lex");

  FrontendResult result;

  result.source         = read_file(filepath);
  result.source_manager = SourceManager(filepath, result.source);

  Lexer lexer(result.source);

  result.tokens = lexer.tokenize();

  result.diagnostics = lexer.diagnostics();

  result.success = result.diagnostics.empty();

  return result;
}

auto FrontendPipeline::parse(const std::string& filepath) -> FrontendResult
{
  auto result = lex(filepath);

  if (!result.success)
  {
    return result;
  }

  auto _stage = PipelineProfiler::instance().scope("parse");

  //
  // persistent arena
  //

  result.ast_context = std::make_unique<ASTContext>();

  //
  // parser
  //

  Parser parser(*result.ast_context, std::move(result.tokens));

  //
  // parse ast
  //

  result.unit = parser.parse();

  //
  // diagnostics
  //

  result.diagnostics = parser.diagnostics();

  result.success = result.diagnostics.empty();

  return result;
}

auto FrontendPipeline::analyze(FrontendResult result) -> FrontendResult
{
  if (!result.success)
  {
    return result;
  }

  auto _stage = PipelineProfiler::instance().scope("sema");

  //
  // semantic context
  //

  SemanticContext sema{*result.ast_context};

  //
  // builtin property registry
  //

  BuiltinProperties builtin_properties{result.ast_context->interner()};

  //
  // semantic pass manager
  //

  SemanticPassManager pass_manager;

  //
  // declaration + duplicate validation
  //

  pass_manager.add_pass<DeclarationPass>(sema);

  //
  // identifier binding
  //

  pass_manager.add_pass<BindingPass>(sema);

  //
  // property semantic validation
  //

  pass_manager.add_pass<PropertyValidationPass>(sema, builtin_properties);

  //
  // run semantic passes
  //

  pass_manager.run(result.unit);

  //
  // collect diagnostics
  //

  const auto& diagnostics = pass_manager.diagnostics();

  result.semantic_diagnostics.insert(result.semantic_diagnostics.end(), diagnostics.begin(),
                                     diagnostics.end());

  //
  // semantic failure
  //

  if (has_errors(result.semantic_diagnostics))
  {
    result.success = false;
  }

  return result;
}

auto FrontendPipeline::analyze_source(const std::string filename, const std::string& source)
  -> FrontendResult
{
  FrontendResult result;

  //
  // virtual source
  //

  result.source = source;

  result.source_manager = SourceManager(filename, source);

  //
  // lexer
  //

  {
    auto _stage = PipelineProfiler::instance().scope("lex");

    Lexer lexer(source);

    result.tokens = lexer.tokenize();

    result.diagnostics = lexer.diagnostics();

    result.success = result.diagnostics.empty();
  }

  //
  // stop on lexer failure
  //

  if (!result.success)
  {
    return result;
  }

  //
  // persistent AST arena
  //

  result.ast_context = std::make_unique<ASTContext>();

  //
  // parser
  //

  {
    auto _stage = PipelineProfiler::instance().scope("parse");

    Parser parser(*result.ast_context, std::move(result.tokens));

    result.unit = parser.parse();

    result.diagnostics = parser.diagnostics();

    result.success = result.diagnostics.empty();
  }

  //
  // stop on parser failure
  //

  if (!result.success)
  {
    return result;
  }

  //
  // semantic analysis
  //

  return analyze(std::move(result));
}

auto FrontendPipeline::graph(FrontendResult result) -> FrontendResult
{
  //
  // semantic analysis required
  //

  result = analyze(std::move(result));

  if (!result.success)
  {
    return result;
  }

  //
  // graph lowering
  //

  {
    auto _stage = PipelineProfiler::instance().scope("graph-lower");

    result.graph_context = std::make_unique<GraphContext>();

    GraphLoweringPass lowering(*result.graph_context);

    result.build_graph = lowering.run(result.unit);
  }

  //
  // graph validation
  //

  auto _stage = PipelineProfiler::instance().scope("graph-validate");

  GraphValidationManager manager;

  manager.add_pass<GraphNormalizationPass>(std::filesystem::current_path());

  //
  // glob expansion must run AFTER normalization (so patterns are absolute
  // and rooted) and BEFORE filesystem validation (so the existence check
  // sees the expanded list, not the patterns themselves). Keep this
  // ordering invariant in sync with docs/Backends.md.
  //

  manager.add_pass<GlobExpansionPass>();

  manager.add_pass<SelfDependencyPass>();

  manager.add_pass<CycleDetectionPass>();

  manager.add_pass<FilesystemValidationPass>();

  manager.run(result.build_graph);

  const auto& diagnostics = manager.diagnostics();

  result.semantic_diagnostics.insert(result.semantic_diagnostics.end(), diagnostics.begin(),
                                     diagnostics.end());

  if (has_errors(diagnostics))
  {
    result.success = false;
  }

  return result;
}

auto FrontendPipeline::graph_source(std::string filename, const std::string& source)
  -> FrontendResult
{
  auto result = analyze_source(std::move(filename), source);

  if (!result.success)
  {
    return result;
  }

  return graph(std::move(result));
}

auto FrontendPipeline::backend(FrontendResult result, const std::string& backend_name)
  -> FrontendResult
{
  //
  // graph pipeline required
  //

  result = graph(std::move(result));

  if (!result.success)
  {
    return result;
  }

  //
  // backend lowering
  //

  {
    auto _stage = PipelineProfiler::instance().scope("backend-lower");

    result.backend_context = std::make_unique<BackendContext>();

    BackendLoweringPass lowering(*result.backend_context);

    result.backend_graph = lowering.run(result.build_graph);
  }

  //
  // backend validation. Each backend wires its own pass list — the cmake
  // backend enforces CMake target-name rules, the ninja backend warns about
  // unsupported constructs. Future backends register here.
  //

  auto _stage = PipelineProfiler::instance().scope("backend-validate");

  BackendValidationManager validation;

  if (backend_name == "ninja")
  {
    validation.add_pass<NinjaValidationPass>();
  }
  else
  {
    //
    // default & cmake share the same validator. Unknown names also fall
    // through here so an out-of-band call still gets target-name checking.
    //

    validation.add_pass<CMakeValidationPass>();
  }

  validation.run(result.backend_graph);

  const auto& diagnostics = validation.diagnostics();

  result.semantic_diagnostics.insert(result.semantic_diagnostics.end(), diagnostics.begin(),
                                     diagnostics.end());

  if (has_errors(diagnostics))
  {
    result.success = false;
  }

  return result;
}

auto FrontendPipeline::backend_source(std::string filename, const std::string& source,
                                      const std::string& backend_name)

  -> FrontendResult
{
  auto result = graph_source(std::move(filename), source);

  if (!result.success)
  {
    return result;
  }

  return backend(std::move(result), backend_name);
}

} // namespace Melon
