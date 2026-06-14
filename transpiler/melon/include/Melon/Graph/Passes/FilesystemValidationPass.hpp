#pragma once

#include <Melon/Graph/GraphPass.hpp>

namespace Melon
{

class FilesystemValidationPass final : public GraphPass
{
public:
  auto run(BuildGraph& graph) -> void override;
};

} // namespace Melon
