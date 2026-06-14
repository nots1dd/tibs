#pragma once

#include <memory>
#include <vector>

namespace Melon
{

class BuildTarget;

class GraphContext
{
public:
  template <typename T, typename... Args>
  auto make(Args&&... args) -> T*
  {
    auto node = std::make_unique<T>(std::forward<Args>(args)...);

    auto* ptr = node.get();

    m_nodes.push_back(std::move(node));

    return ptr;
  }

private:
  std::vector<std::unique_ptr<BuildTarget>> m_nodes;
};

} // namespace Melon
