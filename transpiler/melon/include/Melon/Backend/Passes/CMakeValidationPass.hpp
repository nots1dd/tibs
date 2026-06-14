#pragma once

#include <regex>

#include <Melon/Backend/BackendValidationPass.hpp>

namespace Melon
{

class CMakeValidationPass final : public BackendValidationPass
{
public:
  auto run(BackendGraph& graph) -> void override;

private:
  [[nodiscard]]
  auto is_valid_target_name(const std::string& name) const

    -> bool;

private:
  std::regex m_name_regex{"^[A-Za-z_][A-Za-z0-9_-]*$"};
};

} // namespace Melon
