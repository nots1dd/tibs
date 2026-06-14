#pragma once

#include <algorithm>
#include <functional>
#include <unordered_set>
#include <vector>

namespace Melon
{

template <typename NodeT>
class TopoSort
{
public:
  using DependencyProvider = std::function<std::vector<NodeT*>(NodeT*)>;

public:
  [[nodiscard]]
  static auto sort(const std::vector<NodeT*>& roots, DependencyProvider dependencies)

    -> std::vector<NodeT*>
  {
    std::unordered_set<NodeT*> visited;

    std::vector<NodeT*> result;

    for (auto* node : roots)
    {
      dfs(node, dependencies, visited, result);
    }

    std::reverse(result.begin(), result.end());

    return result;
  }

private:
  static auto dfs(NodeT* node, DependencyProvider dependencies, std::unordered_set<NodeT*>& visited,
                  std::vector<NodeT*>& result)

    -> void
  {
    if (!node)
    {
      return;
    }

    if (visited.contains(node))
    {
      return;
    }

    visited.insert(node);

    for (auto* dependency : dependencies(node))
    {
      dfs(dependency, dependencies, visited, result);
    }

    result.push_back(node);
  }
};

} // namespace Melon
