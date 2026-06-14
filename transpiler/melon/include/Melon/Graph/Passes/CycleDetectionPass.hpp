#pragma once

#include <unordered_set>

#include <Melon/Graph/GraphPass.hpp>

namespace Melon
{

class CycleDetectionPass final
  : public GraphPass
{
public:
  auto run(
    BuildGraph& graph
  ) -> void override;

private:
  auto dfs(BuildTarget* target)
    -> bool;

private:
  std::unordered_set<BuildTarget*> m_visited;

  std::unordered_set<BuildTarget*> m_active;
};

} // namespace Melon
