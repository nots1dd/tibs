#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace Melon
{

//
// the transpile-time probing engine. Detects the project's toolchain and
// answers feature checks (has_header / has_function / has_flag) by compiling
// probe snippets, discovers system dependencies via pkg-config, and fetches
// source dependencies via git. All results are cached; probe failures are
// data (false / not-found), never diagnostics.
//

class ProbeEngine
{
public:
  ProbeEngine();

  //
  // select the compiler. An explicit override (CLI --compiler) wins, then
  // $CXX, then a default search. `languages` comes from the project block;
  // probing needs a C++ compiler unless the project is pure C.
  //

  auto configure(const std::optional<std::string>& compiler_override,
                 const std::vector<std::string>& languages) -> void;

  [[nodiscard]]
  auto toolchain_available() const -> bool;

  [[nodiscard]]
  auto compiler_id() const -> const std::string&;

  [[nodiscard]]
  auto compiler_version() const -> const std::string&;

  //
  // feature checks
  //

  auto has_header(const std::string& header) -> bool;

  auto has_function(const std::string& function) -> bool;

  auto has_flag(const std::string& flag) -> bool;

  //
  // pkg-config discovery. All return empty/false when pkg-config or the
  // package is absent.
  //

  auto pkg_config_exists(const std::string& name) -> bool;

  auto pkg_config_modversion(const std::string& name) -> std::string;

  auto pkg_config_cflags(const std::string& name) -> std::vector<std::string>;

  auto pkg_config_libs(const std::string& name) -> std::vector<std::string>;

  //
  // source acquisition. Clones `url` into `dest` (a no-op when dest already
  // exists and is non-empty). Returns false and fills `error` on failure.
  //

  auto git_fetch(const std::string& url, const std::string& tag,
                 const std::filesystem::path& dest, std::string& error) -> bool;

private:
  auto detect_compiler() -> void;

  auto probe_dir() -> std::filesystem::path;

  auto compile_probe(const std::string& source, const std::string& extra_flags, bool link)
    -> bool;

  std::string m_compiler;

  bool m_available = false;

  std::string m_id = "unknown";

  std::string m_version;

  std::filesystem::path m_probe_dir;

  std::unordered_map<std::string, bool> m_check_cache;
};

} // namespace Melon
