#include <algorithm>

#include <Melon/Graph/Passes/GraphNormalizationPass.hpp>

namespace Melon
{

GraphNormalizationPass::GraphNormalizationPass(std::filesystem::path root)

    : m_root(std::move(root))
{
}

auto GraphNormalizationPass::normalize_path(const std::filesystem::path& path,
                                            const std::filesystem::path& root) const

  -> std::filesystem::path
{
  auto normalized = path.lexically_normal();

  //
  // relative -> rooted
  //

  if (normalized.is_relative())
  {
    normalized = root / normalized;
  }

  return normalized.lexically_normal();
}

auto GraphNormalizationPass::run(BuildGraph& graph)

  -> void
{
  for (auto* target : graph.targets)
  {
    //
    // paths re-root at the directory of the .melon file that declared the
    // target (subdir support); the CLI-provided root is the fallback.
    //

    const auto& root = !target->root_dir.empty() ? target->root_dir : m_root;

    //
    // normalize source files
    //

    for (auto& source : target->sources)
    {
      //
      // generated sources are build-dir-relative; they must not re-root
      //

      if (source.generated)
      {
        continue;
      }

      source.path = normalize_path(source.path, root);
    }

    //
    // normalize include dirs
    //

    for (auto& include : target->include_dirs)
    {
      include.path = normalize_path(include.path, root);
    }

    //
    // deterministic dependency ordering
    //

    std::ranges::sort(target->dependencies,
                      [](const Dependency& lhs, const Dependency& rhs) -> bool
                      {
                        const auto lhs_name = lhs.target ? lhs.target->name.view() : "";
                        const auto rhs_name = rhs.target ? rhs.target->name.view() : "";

                        return lhs_name < rhs_name;
                      });

    //
    // deterministic defines ordering
    //

    std::ranges::sort(target->defines, [](const Define& lhs, const Define& rhs) -> bool
                      { return lhs.value < rhs.value; });
  }
}

} // namespace Melon
