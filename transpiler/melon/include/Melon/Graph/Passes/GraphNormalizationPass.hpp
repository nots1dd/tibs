#pragma once

#include <filesystem>

#include <Melon/Graph/GraphPass.hpp>

namespace Melon
{

class GraphNormalizationPass final : public GraphPass
{
public:
  explicit GraphNormalizationPass(std::filesystem::path root);

  auto run(BuildGraph& graph) -> void override;

private:
  [[nodiscard]] auto normalize_path(const std::filesystem::path& path,
                                    const std::filesystem::path& root) const

    -> std::filesystem::path;

private:
  std::filesystem::path m_root;
};

} // namespace Melon
