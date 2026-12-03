#pragma once

#include <unordered_map>

#include <Melon/Backend/BackendContext.hpp>
#include <Melon/Backend/BackendGraph.hpp>

#include <Melon/Graph/BuildGraph.hpp>

namespace Melon
{

class BackendLoweringPass
{
public:
  explicit BackendLoweringPass(BackendContext& context);

  auto run(const BuildGraph& graph) -> BackendGraph;

private:
  auto lower_target(BuildTarget* target) -> BackendTarget*;

private:
  BackendContext& m_context;

  BackendGraph m_graph;

  std::unordered_map<BuildTarget*, BackendTarget*> m_targets;

  std::unordered_map<const ExternalDependency*, size_t> m_dependency_index;

  std::unordered_map<const GenerateRule*, size_t> m_generate_index;
};

} // namespace Melon
