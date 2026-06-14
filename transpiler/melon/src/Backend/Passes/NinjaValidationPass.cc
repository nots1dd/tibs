#include <Melon/Backend/BackendTarget.hpp>
#include <Melon/Backend/Passes/NinjaValidationPass.hpp>
#include <Melon/Diagnostics/DiagnosticBuilder.hpp>

namespace Melon
{

namespace
{

//
// human-readable label for a project-scope directive that the Ninja backend
// cannot translate. Kept here (rather than in the backend itself) so the
// validation pass alone owns the "what is supported" matrix.
//

auto label_for(const BuildDirective& directive) -> std::string
{
  switch (directive.kind)
  {
    case BuildDirectiveKind::Option:
      return "option " + directive.name;

    case BuildDirectiveKind::Variable:
      return "let / standard " + directive.name;

    case BuildDirectiveKind::Message:
      return "message";

    case BuildDirectiveKind::Conditional:
      return "if/else (configure-time)";

    case BuildDirectiveKind::NativeBlock:
      return "raw block (CMake-specific)";

    case BuildDirectiveKind::Include:
      return "include " + directive.value;

    case BuildDirectiveKind::FetchContent:
      return "fetch_content " + directive.name;

    case BuildDirectiveKind::Package:
      return "package " + directive.name;

    case BuildDirectiveKind::TargetProperty:
      return "conditional target property on " + directive.target_name;
  }

  return {};
}

} // namespace

auto NinjaValidationPass::report_skip(SourceSpan span, const std::string& what) -> void
{
  auto builder =

    DiagnosticBuilder(DiagnosticSeverity::Warning, DiagnosticCode::UnsupportedBackendFeature)
      .primary(span, "Ninja backend cannot express " + what)
      .help("the CMake backend supports this construct; use --name cmake or remove the "
            "construct from this source");

  m_diagnostics.push_back(builder.build());
}

auto NinjaValidationPass::run(BackendGraph& graph) -> void
{
  //
  // walk directive lists recursively. Conditional directives carry then_/
  // else_directives we must descend into so a TargetProperty nested inside
  // an `if` gets reported, not just the outer conditional.
  //

  auto walk = [this](auto& self_ref, const std::vector<BuildDirective>& directives) -> void
  {
    for (const auto& directive : directives)
    {
      report_skip(directive.span, label_for(directive));

      if (directive.kind == BuildDirectiveKind::Conditional)
      {
        self_ref(self_ref, directive.then_directives);

        self_ref(self_ref, directive.else_directives);
      }
    }
  };

  //
  // project-scope directives. Every kind in the BuildDirectiveKind enum is
  // unsupported by Ninja today — the backend only emits per-target build
  // statements. As Melon grows backend-portable concepts (e.g. a future
  // `install` statement) this pass is where the opt-in lands.
  //

  walk(walk, graph.directives);

  //
  // per-target unsupported content:
  //
  //   * native_blocks: verbatim CMake. The block's source span is not stored
  //     on the target (the lowering pass keeps only the body string), so we
  //     attribute the diagnostic to the target's own span.
  //
  //   * directives: TargetProperty directives, possibly inside conditionals.
  //

  for (auto* target : graph.targets)
  {
    if (!target)
    {
      continue;
    }

    for (std::size_t i = 0; i < target->native_blocks.size(); ++i)
    {
      report_skip(target->span,
                  "raw block #" + std::to_string(i + 1) + " on target '" + target->name + "'");
    }

    walk(walk, target->directives);
  }
}

} // namespace Melon
