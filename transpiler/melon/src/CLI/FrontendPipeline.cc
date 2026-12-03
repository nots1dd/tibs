#include <Melon/Backend/BackendContext.hpp>
#include <Melon/Backend/BackendLoweringPass.hpp>
#include <Melon/Backend/BackendValidationPassManager.hpp>
#include <Melon/Backend/Passes/CMakeValidationPass.hpp>
#include <Melon/Backend/Passes/NinjaValidationPass.hpp>
#include <Melon/CLI/FileUtils.hpp>
#include <Melon/CLI/FrontendPipeline.hpp>
#include <Melon/Diagnostics/DiagnosticBuilder.hpp>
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
#include <Melon/Support/PipelineProfiler.hpp>

#include <Melon/AST/DeclarationNodes.hpp>
#include <Melon/AST/ProjectNode.hpp>
#include <Melon/AST/SubdirNode.hpp>

#include <unordered_map>
#include <unordered_set>

namespace Melon
{

namespace
{

//
// `success` rides only on error-class diagnostics. Warnings print but do not
// abort the pipeline.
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

//
// find every subdir statement reachable in a statement list (project blocks
// and conditional branches included — discovery is unconditional; lowering
// decides which branches actually configure).
//

void find_subdirs(const StatementList& statements, std::vector<const SubdirNode*>& out)
{
  for (auto* statement : statements)
  {
    if (!statement)
    {
      continue;
    }

    if (auto* subdir = dynamic_cast<SubdirNode*>(statement))
    {
      out.push_back(subdir);

      continue;
    }

    if (auto* project = dynamic_cast<ProjectNode*>(statement))
    {
      find_subdirs(project->statements, out);

      continue;
    }

    if (auto* conditional = dynamic_cast<ConditionalNode*>(statement))
    {
      find_subdirs(conditional->then_statements, out);
      find_subdirs(conditional->else_statements, out);
    }
  }
}

//
// parse <dir>/melon.build for every subdir statement, recursively. Children
// share the root's ASTContext so interned names compare across files.
//

void discover_subdirs(FrontendResult& result, ASTContext& ast,
                      std::unordered_set<std::string>& visited)
{
  std::vector<const SubdirNode*> subdirs;

  find_subdirs(result.unit.statements, subdirs);

  for (const auto* subdir : subdirs)
  {
    const auto child_dir = (result.dir / subdir->path).lexically_normal();

    const auto canonical = std::filesystem::weakly_canonical(child_dir).generic_string();

    if (!visited.insert(canonical).second)
    {
      result.diagnostics.push_back(
        DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::SubdirCycle)
          .primary(subdir->span, "subdir '" + subdir->path + "' forms a cycle")
          .help("each directory can be entered once; remove the circular subdir chain")
          .build());

      result.success = false;

      continue;
    }

    const auto child_file = child_dir / "melon.build";

    if (!std::filesystem::exists(child_file))
    {
      result.diagnostics.push_back(
        DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::SubdirNotFound)
          .primary(subdir->span,
                   "subdir '" + subdir->path + "' has no melon.build")
          .help("create " + child_file.generic_string() + " or remove the subdir statement")
          .build());

      result.success = false;

      continue;
    }

    auto child = std::make_unique<FrontendResult>();

    child->dir            = child_dir;
    child->via            = subdir;
    child->source         = read_file(child_file.string());
    child->source_manager = SourceManager(child_file.string(), child->source);

    {
      Lexer lexer(child->source);

      child->tokens      = lexer.tokenize();
      child->diagnostics = lexer.diagnostics();
      child->success     = child->diagnostics.empty();
    }

    if (child->success)
    {
      Parser parser(ast, std::move(child->tokens));

      child->unit        = parser.parse();
      child->diagnostics = parser.diagnostics();
      child->success     = child->diagnostics.empty();
    }

    if (!child->success)
    {
      result.success = false;
    }

    discover_subdirs(*child, ast, visited);

    result.children.push_back(std::move(child));
  }
}

//
// preorder flattening of the file tree: root first, then children in
// discovery order.
//

void flatten_units(FrontendResult& result, std::vector<FrontendResult*>& out)
{
  out.push_back(&result);

  for (auto& child : result.children)
  {
    flatten_units(*child, out);
  }
}

//
// run a semantic pass over each unit in turn, attributing the newly emitted
// diagnostics to the unit that produced them (each unit renders against its
// own SourceManager).
//

template <typename Pass>
void run_on_units(Pass& pass, const std::vector<FrontendResult*>& units)
{
  for (auto* unit : units)
  {
    const auto before = pass.diagnostics().size();

    pass.run(unit->unit);

    const auto& diagnostics = pass.diagnostics();

    unit->semantic_diagnostics.insert(unit->semantic_diagnostics.end(),
                                      diagnostics.begin() + static_cast<std::ptrdiff_t>(before),
                                      diagnostics.end());
  }
}

auto subtree_has_errors(const FrontendResult& result) -> bool
{
  if (has_errors(result.diagnostics) || has_errors(result.semantic_diagnostics))
  {
    return true;
  }

  for (const auto& child : result.children)
  {
    if (!child->success || subtree_has_errors(*child))
    {
      return true;
    }
  }

  return false;
}

//
// shared lexing core: tokenizes `source` into a fresh FrontendResult.
//

auto lex_source(const std::string& filename, const std::string& source,
                std::filesystem::path dir) -> FrontendResult
{
  auto _stage = PipelineProfiler::instance().scope("lex");

  FrontendResult result;

  result.source         = source;
  result.source_manager = SourceManager(filename, result.source);
  result.dir            = std::move(dir);

  Lexer lexer(result.source);

  result.tokens = lexer.tokenize();

  result.diagnostics = lexer.diagnostics();

  result.success = result.diagnostics.empty();

  return result;
}

//
// shared parse core: fills unit/diagnostics/success from the token stream,
// allocating the shared AST arena on first use.
//

void parse_core(FrontendResult& result)
{
  auto _stage = PipelineProfiler::instance().scope("parse");

  if (!result.ast_context)
  {
    result.ast_context = std::make_unique<ASTContext>();
  }

  Parser parser(*result.ast_context, std::move(result.tokens));

  result.unit        = parser.parse();
  result.diagnostics = parser.diagnostics();
  result.success     = result.diagnostics.empty();
}

} // namespace

auto FrontendPipeline::lex(const std::string& filepath) -> FrontendResult
{
  return lex_source(filepath, read_file(filepath),
                    std::filesystem::absolute(filepath).parent_path());
}

auto FrontendPipeline::parse(const std::string& filepath) -> FrontendResult
{
  auto result = lex(filepath);

  if (!result.success)
  {
    return result;
  }

  parse_core(result);

  if (!result.success)
  {
    return result;
  }

  //
  // subdir discovery: load and parse child files into result.children
  //

  std::unordered_set<std::string> visited;

  visited.insert(std::filesystem::weakly_canonical(result.dir).generic_string());

  discover_subdirs(result, *result.ast_context, visited);

  return result;
}

auto FrontendPipeline::analyze(FrontendResult result) -> FrontendResult
{
  if (!result.success)
  {
    return result;
  }

  auto _stage = PipelineProfiler::instance().scope("sema");

  SemanticContext sema{*result.ast_context};

  BuiltinProperties builtin_properties{result.ast_context->interner()};

  std::vector<FrontendResult*> units;

  flatten_units(result, units);

  //
  // file structure first (S021): a file with the wrong shape cascades into
  // pages of misleading binding errors (every identifier unresolved), so a
  // structural failure stops semantic analysis right here.
  //

  PropertyValidationPass structure{sema, builtin_properties, /*is_root=*/true};

  structure.check_file_structure(result.unit);

  result.semantic_diagnostics.insert(result.semantic_diagnostics.end(),
                                     structure.diagnostics().begin(),
                                     structure.diagnostics().end());

  PropertyValidationPass structure_child{sema, builtin_properties, /*is_root=*/false};

  for (auto* unit : units)
  {
    if (unit == &result)
    {
      continue;
    }

    const auto before = structure_child.diagnostics().size();

    structure_child.check_file_structure(unit->unit);

    const auto& diagnostics = structure_child.diagnostics();

    unit->semantic_diagnostics.insert(unit->semantic_diagnostics.end(),
                                      diagnostics.begin() + static_cast<std::ptrdiff_t>(before),
                                      diagnostics.end());
  }

  if (subtree_has_errors(result))
  {
    result.success = false;

    return result;
  }

  //
  // declarations hoist across ALL files before binding runs, so a subdir
  // child can reference targets declared later in the root file and vice
  // versa.
  //

  DeclarationPass declaration{sema};

  run_on_units(declaration, units);

  BindingPass binding{sema};

  run_on_units(binding, units);

  //
  // property validation: the root file and child files follow different
  // project-block rules.
  //

  PropertyValidationPass validation_root{sema, builtin_properties, /*is_root=*/true};

  run_on_units(validation_root, {units.front()});

  PropertyValidationPass validation_children{sema, builtin_properties, /*is_root=*/false};

  run_on_units(validation_children, {units.begin() + 1, units.end()});

  if (subtree_has_errors(result))
  {
    result.success = false;
  }

  return result;
}

auto FrontendPipeline::analyze_source(const std::string filename, const std::string& source)
  -> FrontendResult
{
  //
  // virtual source rooted at the working directory; subdir statements inside
  // it surface G010 at graph time.
  //

  auto result = lex_source(filename, source, std::filesystem::current_path());

  if (!result.success)
  {
    return result;
  }

  parse_core(result);

  if (!result.success)
  {
    return result;
  }

  //
  // semantic analysis
  //

  return analyze(std::move(result));
}

auto FrontendPipeline::graph(FrontendResult result, const ConfigureSettings& settings)
  -> FrontendResult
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
  // configure + graph lowering
  //

  {
    auto _stage = PipelineProfiler::instance().scope("graph-lower");

    result.graph_context = std::make_unique<GraphContext>();

    ConfigContext config;

    config.apply_overrides(settings.option_overrides);

    config.compiler_override = settings.compiler;

    if (settings.host_os)
    {
      config.host_os = *settings.host_os;
    }

    if (settings.host_arch)
    {
      config.host_arch = *settings.host_arch;
    }

    //
    // flatten the file tree into units and index each subdir statement to
    // the unit it loaded
    //

    std::vector<FrontendResult*> files;

    flatten_units(result, files);

    std::unordered_map<FrontendResult*, size_t> file_index;

    for (size_t i = 0; i < files.size(); ++i)
    {
      file_index[files[i]] = i;
    }

    std::vector<std::unordered_map<const SubdirNode*, size_t>> child_maps(files.size());

    for (size_t i = 0; i < files.size(); ++i)
    {
      for (auto& child : files[i]->children)
      {
        child_maps[i][child->via] = file_index[child.get()];
      }
    }

    std::vector<GraphLoweringPass::Unit> units;

    units.reserve(files.size());

    for (size_t i = 0; i < files.size(); ++i)
    {
      units.push_back(GraphLoweringPass::Unit{
        .unit = &files[i]->unit, .dir = files[i]->dir, .children = &child_maps[i]});
    }

    std::vector<Diagnostic> lowering_diagnostics;

    GraphLoweringPass lowering(*result.graph_context, config, lowering_diagnostics);

    result.build_graph = lowering.run(units);

    result.semantic_diagnostics.insert(result.semantic_diagnostics.end(),
                                       lowering_diagnostics.begin(), lowering_diagnostics.end());

    if (has_errors(lowering_diagnostics))
    {
      result.success = false;

      return result;
    }
  }

  //
  // graph validation
  //

  auto _stage = PipelineProfiler::instance().scope("graph-validate");

  GraphValidationManager manager;

  manager.add_pass<GraphNormalizationPass>(result.dir);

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

auto FrontendPipeline::graph_source(std::string filename, const std::string& source,
                                    const ConfigureSettings& settings) -> FrontendResult
{
  auto result = analyze_source(std::move(filename), source);

  if (!result.success)
  {
    return result;
  }

  return graph(std::move(result), settings);
}

auto FrontendPipeline::backend(FrontendResult result, const std::string& backend_name,
                               const ConfigureSettings& settings) -> FrontendResult
{
  //
  // graph pipeline required
  //

  result = graph(std::move(result), settings);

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
  // backend enforces CMake target-name rules, the ninja backend validates
  // what its executor model can express. Future backends register here.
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
                                      const std::string& backend_name,
                                      const ConfigureSettings& settings) -> FrontendResult
{
  auto result = graph_source(std::move(filename), source, settings);

  if (!result.success)
  {
    return result;
  }

  return backend(std::move(result), backend_name, settings);
}

} // namespace Melon
