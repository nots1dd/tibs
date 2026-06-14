#include <algorithm>

#include <Melon/Graph/Passes/GraphNormalizationPass.hpp>

namespace Melon
{

GraphNormalizationPass::GraphNormalizationPass(std::filesystem::path root)

    : m_root(std::move(root))
{
}

auto GraphNormalizationPass::normalize_path(const std::filesystem::path& path) const

  -> std::filesystem::path
{
  auto normalized = path.lexically_normal();

  //
  // relative -> rooted
  //

  if (normalized.is_relative())
  {
    normalized = m_root / normalized;
  }

  return normalized.lexically_normal();
}

auto GraphNormalizationPass::run(BuildGraph& graph)

  -> void
{
  for (auto* target : graph.targets)
  {
    //
    // normalize source files
    //

    for (auto& source : target->sources)
    {
      source.path = normalize_path(source.path);
    }

    //
    // normalize include dirs
    //

    for (auto& include : target->include_dirs)
    {
      include.path = normalize_path(include.path);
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
