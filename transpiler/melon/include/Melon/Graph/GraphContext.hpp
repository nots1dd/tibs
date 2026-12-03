#pragma once

#include <functional>
#include <memory>
#include <vector>

namespace Melon
{

//
// owning arena for graph-level objects (targets, external dependencies,
// generate rules). Type-erased storage so every graph node kind shares one
// home; lifetimes bind to the context.
//

class GraphContext
{
public:
  template <typename T, typename... Args>
  auto make(Args&&... args) -> T*
  {
    auto node = std::make_unique<T>(std::forward<Args>(args)...);

    auto* ptr = node.get();

    m_nodes.emplace_back(node.release(), [](void* p) { delete static_cast<T*>(p); });

    return ptr;
  }

private:
  std::vector<std::unique_ptr<void, std::function<void(void*)>>> m_nodes;
};

} // namespace Melon
