#pragma once

#include <memory>
#include <vector>
#include <Melon/Backend/BackendTarget.hpp>

namespace Melon
{

class BackendContext
{
public:
  template <typename T, typename... Args>
  auto make(Args&&... args) -> T*
  {
    static_assert(std::is_same_v<T, BackendTarget>,
                  "BackendContext currently owns only BackendTarget");
    auto  target = std::make_unique<T>(std::forward<Args>(args)...);
    auto* ptr    = target.get();
    m_targets.push_back(std::move(target));
    return ptr;
  }

private:
  std::vector<std::unique_ptr<BackendTarget>> m_targets;
};

} // namespace Melon
