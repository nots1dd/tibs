#pragma once

#include <vector>

#include <Melon/AST/TranslationUnit.hpp>
#include <Melon/Diagnostics/Diagnostic.hpp>

namespace Melon
{

class SemanticPass
{
public:
  virtual ~SemanticPass() = default;

  virtual auto run(
    TranslationUnit& unit
  ) -> void = 0;

  [[nodiscard]]
  virtual auto diagnostics() const
    -> const std::vector<Diagnostic>& = 0;
};

} // namespace Melon
