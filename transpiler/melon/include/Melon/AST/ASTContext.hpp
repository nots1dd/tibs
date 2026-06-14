#pragma once

#include <memory>
#include <type_traits>
#include <utility>
#include <vector>

#include <Melon/AST/ASTNode.hpp>
#include <Melon/Support/InternedString.hpp>
#include <Melon/Support/StringInterner.hpp>

namespace Melon
{

class ASTContext
{
public:
  ASTContext() = default;

  ASTContext(const ASTContext&) = delete;

  auto operator=(const ASTContext&) -> ASTContext& = delete;

  ASTContext(ASTContext&&) = delete;

  auto operator=(ASTContext&&) -> ASTContext& = delete;

  ~ASTContext() = default;

  auto intern(std::string_view value) -> InternedString { return m_interner.intern(value); }

  [[nodiscard]]
  auto interner() -> StringInterner&
  {
    return m_interner;
  }

  [[nodiscard]]
  auto interner() const -> const StringInterner&
  {
    return m_interner;
  }

  template <typename T, typename... Args>
  auto make(Args&&... args) -> T*
  {
    static_assert(std::is_base_of_v<ASTNode, T>,
                  "ASTContext::make<T>() requires T to derive from ASTNode");

    auto node = std::make_unique<T>(std::forward<Args>(args)...);

    auto* ptr = node.get();

    m_nodes.push_back(std::move(node));

    return ptr;
  }

private:
  std::vector<std::unique_ptr<ASTNode>> m_nodes;
  StringInterner m_interner;
};

} // namespace Melon
