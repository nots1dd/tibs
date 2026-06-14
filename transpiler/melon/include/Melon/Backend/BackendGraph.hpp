#pragma once

#include <vector>

#include <Melon/Backend/BackendTarget.hpp>
#include <Melon/Graph/BuildDirective.hpp>

namespace Melon
{

struct BackendGraph
{
  std::string project_name;

  std::vector<BuildDirective> directives;

  std::vector<BackendTarget*> targets;
};

} // namespace Melon
