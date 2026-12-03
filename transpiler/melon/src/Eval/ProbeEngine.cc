#include <Melon/Eval/ProbeEngine.hpp>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>

#if !defined(_WIN32)
#include <unistd.h>
#else
#include <process.h>
#define getpid _getpid
#endif

#include <Melon/Support/Subprocess.hpp>

namespace Melon
{

namespace
{

auto split_words(const std::string& text) -> std::vector<std::string>
{
  std::istringstream stream(text);

  std::vector<std::string> words;

  std::string word;

  while (stream >> word)
  {
    words.push_back(word);
  }

  return words;
}

auto trim(std::string text) -> std::string
{
  const auto first = text.find_first_not_of(" \t\r\n");

  if (first == std::string::npos)
  {
    return {};
  }

  const auto last = text.find_last_not_of(" \t\r\n");

  return text.substr(first, last - first + 1);
}

//
// pull a `#define NAME value` line out of a compiler macro dump.
//

auto macro_value(const std::string& dump, const std::string& name) -> std::string
{
  const std::string needle = "#define " + name + " ";

  auto pos = dump.find(needle);

  if (pos == std::string::npos)
  {
    return {};
  }

  pos += needle.size();

  const auto end = dump.find('\n', pos);

  return trim(dump.substr(pos, end - pos));
}

} // namespace

ProbeEngine::ProbeEngine() = default;

auto ProbeEngine::configure(const std::optional<std::string>& compiler_override,
                            const std::vector<std::string>& languages) -> void
{
  if (compiler_override)
  {
    m_compiler = *compiler_override;
  }
  else if (const char* env = std::getenv("CXX"))
  {
    m_compiler = env;
  }
  else
  {
    const bool needs_c_only =
      !languages.empty() &&
      std::ranges::find(languages, "cpp") == languages.end() &&
      std::ranges::find(languages, "c") != languages.end();

    m_compiler = needs_c_only ? "cc" : "c++";
  }

  detect_compiler();
}

auto ProbeEngine::toolchain_available() const -> bool { return m_available; }

auto ProbeEngine::compiler_id() const -> const std::string& { return m_id; }

auto ProbeEngine::compiler_version() const -> const std::string& { return m_version; }

auto ProbeEngine::detect_compiler() -> void
{
  //
  // the preprocessor macro dump is the robust way to identify a compiler:
  // --version output format varies, the predefined macros do not.
  //

  const auto result = run_subprocess(m_compiler + " -x c++ -dM -E /dev/null");

  if (result.exit_code != 0 || result.output.empty())
  {
    m_available = false;

    return;
  }

  m_available = true;

  if (!macro_value(result.output, "_MSC_VER").empty() &&
      macro_value(result.output, "__clang__").empty())
  {
    m_id      = "msvc";
    m_version = macro_value(result.output, "_MSC_VER");
  }
  else if (!macro_value(result.output, "__clang__").empty())
  {
    const bool apple = !macro_value(result.output, "__apple_build_version__").empty();

    m_id = apple ? "apple-clang" : "clang";

    m_version = macro_value(result.output, "__clang_major__") + "." +
                macro_value(result.output, "__clang_minor__") + "." +
                macro_value(result.output, "__clang_patchlevel__");
  }
  else if (!macro_value(result.output, "__GNUC__").empty())
  {
    m_id = "gcc";

    m_version = macro_value(result.output, "__GNUC__") + "." +
                macro_value(result.output, "__GNUC_MINOR__") + "." +
                macro_value(result.output, "__GNUC_PATCHLEVEL__");
  }
}

auto ProbeEngine::probe_dir() -> std::filesystem::path
{
  if (m_probe_dir.empty())
  {
    m_probe_dir = std::filesystem::temp_directory_path() /
                  ("melon-probe-" + std::to_string(::getpid()));

    std::error_code ec;

    std::filesystem::create_directories(m_probe_dir, ec);
  }

  return m_probe_dir;
}

auto ProbeEngine::compile_probe(const std::string& source, const std::string& extra_flags,
                                bool link) -> bool
{
  if (!m_available)
  {
    return false;
  }

  const auto dir  = probe_dir();
  const auto file = dir / "probe.cc";

  {
    std::ofstream stream(file);

    stream << source;
  }

  std::string command = m_compiler + " " + extra_flags;

  if (link)
  {
    command += " " + file.string() + " -o " + (dir / "probe.bin").string();
  }
  else
  {
    command += " -fsyntax-only " + file.string();
  }

  return run_subprocess(command).exit_code == 0;
}

auto ProbeEngine::has_header(const std::string& header) -> bool
{
  const auto key = "header:" + header;

  if (const auto found = m_check_cache.find(key); found != m_check_cache.end())
  {
    return found->second;
  }

  const bool result = compile_probe("#include <" + header + ">\n", "", false);

  m_check_cache[key] = result;

  return result;
}

auto ProbeEngine::has_function(const std::string& function) -> bool
{
  const auto key = "function:" + function;

  if (const auto found = m_check_cache.find(key); found != m_check_cache.end())
  {
    return found->second;
  }

  //
  // link test, autoconf-style: declare the symbol ourselves and reference its
  // address; a missing function fails at link time. del should be char() so
  // the declaration never collides with a real prototype from a header.
  //

  const std::string source = "extern \"C\" char " + function + "();\n"
                             "int main() { return &" + function + " != nullptr ? 0 : 1; }\n";

  const bool result = compile_probe(source, "", true);

  m_check_cache[key] = result;

  return result;
}

auto ProbeEngine::has_flag(const std::string& flag) -> bool
{
  const auto key = "flag:" + flag;

  if (const auto found = m_check_cache.find(key); found != m_check_cache.end())
  {
    return found->second;
  }

  //
  // -Werror turns "unknown warning option" warnings into errors so
  // unsupported flags fail the probe on both gcc and clang.
  //

  const bool result = compile_probe("", "-Werror " + flag, false);

  m_check_cache[key] = result;

  return result;
}

auto ProbeEngine::pkg_config_exists(const std::string& name) -> bool
{
  return run_subprocess("pkg-config --exists " + name).exit_code == 0;
}

auto ProbeEngine::pkg_config_modversion(const std::string& name) -> std::string
{
  if (!pkg_config_exists(name))
  {
    return {};
  }

  return trim(run_subprocess("pkg-config --modversion " + name).output);
}

auto ProbeEngine::pkg_config_cflags(const std::string& name) -> std::vector<std::string>
{
  if (!pkg_config_exists(name))
  {
    return {};
  }

  return split_words(run_subprocess("pkg-config --cflags " + name).output);
}

auto ProbeEngine::pkg_config_libs(const std::string& name) -> std::vector<std::string>
{
  if (!pkg_config_exists(name))
  {
    return {};
  }

  return split_words(run_subprocess("pkg-config --libs " + name).output);
}

auto ProbeEngine::git_fetch(const std::string& url, const std::string& tag,
                            const std::filesystem::path& dest, std::string& error) -> bool
{
  std::error_code ec;

  if (std::filesystem::is_directory(dest, ec) && !std::filesystem::is_empty(dest, ec))
  {
    return true;
  }

  std::filesystem::create_directories(dest.parent_path(), ec);

  std::string command = "git clone --depth 1 ";

  if (!tag.empty())
  {
    command += "--branch " + tag + " ";
  }

  command += url + " " + dest.string();

  if (run_subprocess(command).exit_code != 0)
  {
    error = "git clone failed for " + url;

    return false;
  }

  return true;
}

} // namespace Melon
