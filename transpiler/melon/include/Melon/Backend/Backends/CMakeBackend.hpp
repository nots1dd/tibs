#pragma once

#include <Melon/Backend/Backend.hpp>

namespace Melon
{

class CMakeBackend final : public Backend
{
public:


  auto emit(std::ostream& stream, const BackendGraph& graph) -> void override;

private:
  auto emit_dependencies_decl(std::ostream& stream, const BackendGraph& graph) -> void;

  auto emit_generates(std::ostream& stream, const BackendGraph& graph) -> void;

  auto emit_target(std::ostream& stream, const BackendTarget& target, const BackendGraph& graph)
    -> void;

  auto emit_sources(std::ostream& stream, const BackendTarget& target,
                    const BackendGraph& graph) -> void;

  auto emit_dependencies(std::ostream& stream, const BackendTarget& target) -> void;

  auto emit_external_dependencies(std::ostream& stream, const BackendTarget& target,
                                  const BackendGraph& graph) -> void;

  auto emit_aliases(std::ostream& stream, const BackendTarget& target) -> void;

  auto emit_target_properties(std::ostream& stream, const BackendTarget& target) -> void;

  auto emit_native_blocks(std::ostream& stream, const BackendTarget& target) -> void;

  auto emit_tests(std::ostream& stream, const BackendGraph& graph) -> void;

  auto emit_install(std::ostream& stream, const BackendGraph& graph) -> void;

  //
  // render a source path for the emitted file: relative to the project root
  // when under it, absolute otherwise. Generated sources render under the
  // CMake binary dir.
  //

  auto render_path(const std::filesystem::path& path, const BackendGraph& graph,
                   bool generated) const -> std::string;
};

} // namespace Melon
