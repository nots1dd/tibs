#include <Melon/Graph/GraphPrinter.hpp>

namespace Melon
{

auto GraphPrinter::target_type_name(TargetType type) -> const char*
{
  switch (type)
  {
    case TargetType::Executable:
      return "executable";

    case TargetType::StaticLibrary:
      return "static_library";

    case TargetType::SharedLibrary:
      return "shared_library";

    case TargetType::Interface:
      return "interface";
  }

  return "unknown";
}

auto GraphPrinter::print(std::ostream& stream, const BuildGraph& graph, bool unicode) -> void
{
  const char* branch = unicode ? "├── " : "|-- ";

  const char* last_branch = unicode ? "└── " : "`-- ";

  const char* pipe = unicode ? "│   " : "|   ";

  const char* indent = "    ";

  stream << "BuildGraph\n";

  for (size_t target_index = 0; target_index < graph.targets.size(); ++target_index)
  {
    const auto* target = graph.targets[target_index];

    const bool last_target = target_index + 1 == graph.targets.size();

    stream << (last_target ? last_branch : branch)

           << target_type_name(target->type)

           << ' '

           << target->name.view()

           << '\n';

    const auto prefix = last_target ? indent : pipe;

    //
    // sources
    //

    if (!target->sources.empty())
    {
      stream << prefix << branch << "sources\n";

      for (size_t i = 0; i < target->sources.size(); ++i)
      {
        const bool last = i + 1 == target->sources.size();

        stream << prefix << pipe << (last ? last_branch : branch)

               << target->sources[i].path << '\n';
      }
    }

    //
    // include dirs
    //

    if (!target->include_dirs.empty())
    {
      stream << prefix << branch << "include_dirs\n";

      for (size_t i = 0; i < target->include_dirs.size(); ++i)
      {
        const bool last = i + 1 == target->include_dirs.size();

        stream << prefix << pipe << (last ? last_branch : branch)

               << target->include_dirs[i].path << '\n';
      }
    }

    //
    // defines
    //

    if (!target->defines.empty())
    {
      stream << prefix << branch << "defines\n";

      for (size_t i = 0; i < target->defines.size(); ++i)
      {
        const bool last = i + 1 == target->defines.size();

        stream << prefix << pipe << (last ? last_branch : branch)

               << target->defines[i].value << '\n';
      }
    }

    //
    // dependencies
    //

    if (!target->dependencies.empty())
    {
      stream << prefix << branch << "deps\n";

      for (size_t i = 0; i < target->dependencies.size(); ++i)
      {
        const bool last = i + 1 == target->dependencies.size();

        stream << prefix << pipe << (last ? last_branch : branch)

               << target->dependencies[i].target->name.view()

               << '\n';
      }
    }

    //
    // external dependencies
    //

    if (!target->external_dependencies.empty())
    {
      stream << prefix << branch << "external deps\n";

      for (size_t i = 0; i < target->external_dependencies.size(); ++i)
      {
        const bool last = i + 1 == target->external_dependencies.size();

        stream << prefix << pipe << (last ? last_branch : branch)

               << target->external_dependencies[i].dependency->name

               << '\n';
      }
    }

    //
    // raw system libraries
    //

    if (!target->link_libraries.empty())
    {
      stream << prefix << branch << "system libs\n";

      for (size_t i = 0; i < target->link_libraries.size(); ++i)
      {
        const bool last = i + 1 == target->link_libraries.size();

        stream << prefix << pipe << (last ? last_branch : branch)

               << target->link_libraries[i].value

               << '\n';
      }
    }
  }
}

} // namespace Melon
