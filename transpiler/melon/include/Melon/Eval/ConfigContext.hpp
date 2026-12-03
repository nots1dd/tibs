#pragma once

#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include <Melon/AST/DeclarationNodes.hpp>
#include <Melon/Diagnostics/Diagnostic.hpp>
#include <Melon/Eval/ProbeEngine.hpp>
#include <Melon/Eval/Value.hpp>

namespace Melon
{

//
// CLI-provided configuration: -D option overrides plus host/compiler
// overrides for cross-targeting. Threaded from the CLI into the graph stage.
//

struct ConfigureSettings
{
  std::vector<std::pair<std::string, std::string>> option_overrides;

  std::optional<std::string> compiler;

  std::optional<std::string> host_os;

  std::optional<std::string> host_arch;
};

//
// the configuration context the configure step evaluates against. Options
// and variables are ordered (declared top-down); host/compiler facts are
// fixed at construction; dependency and generate state accumulates as
// declarations lower.
//

class ConfigContext
{
public:
  struct OptionDecl
  {
    OptionType type = OptionType::Bool;

    std::vector<std::string> choices;

    Value value;

    std::string description;
  };

  ConfigContext();

  //
  // facts
  //

  std::string project_name;
  std::string project_version;
  std::string host_os;
  std::string host_arch;

  //
  // CLI --compiler override, applied when the graph stage configures the
  // probe toolchain.
  //

  std::optional<std::string> compiler_override;

  auto probes() -> ProbeEngine&;

  //
  // options and variables. Both report duplicate declarations (S011) and
  // return false on failure. Options consume a matching -D override when
  // present; leftover overrides are diagnosed by finish_overrides (C002).
  //

  auto declare_option(const std::string& name, OptionDecl decl, SourceSpan span,
                      std::vector<Diagnostic>& diagnostics) -> bool;

  auto set_variable(const std::string& name, Value value, SourceSpan span,
                    std::vector<Diagnostic>& diagnostics) -> bool;

  [[nodiscard]]
  auto lookup(const std::string& name) const -> const Value*;

  auto apply_overrides(std::vector<std::pair<std::string, std::string>> overrides) -> void;

  auto finish_overrides(std::vector<Diagnostic>& diagnostics) -> void;

  //
  // dependency / generate state
  //

  auto set_dependency_found(const std::string& name, bool found) -> void;

  [[nodiscard]]
  auto dependency_found(const std::string& name) const -> std::optional<bool>;

  auto set_generate_outputs(const std::string& name, std::vector<std::string> outputs) -> void;

  [[nodiscard]]
  auto generate_outputs(const std::string& name) const -> const std::vector<std::string>*;

private:
  ProbeEngine m_probes;

  std::unordered_map<std::string, OptionDecl> m_options;

  std::unordered_map<std::string, Value> m_variables;

  std::unordered_map<std::string, bool> m_dependencies;

  std::unordered_map<std::string, std::vector<std::string>> m_generates;

  std::vector<std::pair<std::string, std::string>> m_overrides;

  std::unordered_set<std::string> m_consumed_overrides;
};

} // namespace Melon
