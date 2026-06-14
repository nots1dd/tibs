#pragma once

#include <ostream>

#include <Melon/Graph/BuildGraph.hpp>

namespace Melon
{

class GraphPrinter
{
public:
  static auto print(std::ostream& stream, const BuildGraph& graph, bool unicode = true) -> void;

private:
  static auto target_type_name(TargetType type) -> const char*;
};

} // namespace Melon
