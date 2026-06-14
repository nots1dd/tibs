#pragma once

#include <Melon/Graph/BuildTarget.hpp>
#include <Melon/Graph/BuildDirective.hpp>

namespace Melon
{

struct BuildGraph
{
  std::string project_name;

  std::vector<BuildDirective> directives;

  std::vector<BuildTarget*> targets;
};

} // namespace Melon
