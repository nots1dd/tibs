#pragma once

#include <Melon/Backend/Backend.hpp>
#include <Melon/Graph/BuildDirective.hpp>

namespace Melon
{

class CMakeBackend final : public Backend
{
public:
  using Backend::Backend;

  auto emit(std::ostream& stream, const BackendGraph& graph) -> void override;

private:
  auto emit_target(std::ostream& stream, const BackendTarget& target) -> void;

  auto emit_sources(std::ostream& stream, const BackendTarget& target) -> void;

  auto emit_include_dirs(std::ostream& stream, const BackendTarget& target) -> void;

  auto emit_defines(std::ostream& stream, const BackendTarget& target) -> void;

  auto emit_dependencies(std::ostream& stream, const BackendTarget& target) -> void;

  auto emit_compile_options(std::ostream& stream, const BackendTarget& target) -> void;

  auto emit_link_libraries(std::ostream& stream, const BackendTarget& target) -> void;

  auto emit_aliases(std::ostream& stream, const BackendTarget& target) -> void;

  auto emit_standards(std::ostream& stream, const BackendTarget& target) -> void;

  auto emit_native_blocks(std::ostream& stream, const BackendTarget& target) -> void;

  auto emit_directives(std::ostream& stream, const std::vector<BuildDirective>& directives,
                       size_t indent = 0) -> void;
};

} // namespace Melon
