#include <Melon/Graph/Passes/GlobExpansionPass.hpp>

#include <Melon/Diagnostics/DiagnosticBuilder.hpp>
#include <Melon/Support/Glob.hpp>

namespace Melon
{

auto GlobExpansionPass::run(BuildGraph& graph) -> void
{
  for (auto* target : graph.targets)
  {
    if (!target)
    {
      continue;
    }

    //
    // build a fresh sources list so we can replace pattern entries with
    // their expansions without mutating the vector while iterating.
    //

    std::vector<SourceFile> expanded;

    expanded.reserve(target->sources.size());

    for (const auto& source : target->sources)
    {
      const auto path_str = source.path.generic_string();

      //
      // generated sources are concrete paths by construction and never
      // globbed.
      //

      if (source.generated || !is_glob_pattern(path_str))
      {
        expanded.push_back(source);

        continue;
      }

      const auto matches = expand_glob(source.path);

      if (matches.empty())
      {
        auto builder =

          DiagnosticBuilder(DiagnosticSeverity::Warning, DiagnosticCode::NoGlobMatch)
            .primary(source.span,
                     "pattern '" + path_str + "' matched no files")
            .help("check the pattern; --suppress G006 silences this warning if the empty match "
                  "is intentional (e.g. platform-gated sources)");

        m_diagnostics.push_back(builder.build());

        //
        // drop the pattern from the source list — leaving it would cause
        // FilesystemValidationPass to also flag it as missing, double-
        // counting one issue.
        //

        continue;
      }

      for (const auto& match : matches)
      {
        //
        // expanded entries inherit the pattern's source span so any later
        // diagnostic (e.g. a G004 duplicate or a per-file backend warning)
        // can still point users at the original Melon line.
        //

        expanded.push_back(SourceFile{.path = match, .span = source.span});
      }
    }

    target->sources = std::move(expanded);
  }
}

} // namespace Melon
