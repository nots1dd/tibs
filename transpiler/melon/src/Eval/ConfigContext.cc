#include <Melon/Eval/ConfigContext.hpp>

#include <charconv>
#include <system_error>

#include <Melon/Diagnostics/DiagnosticBuilder.hpp>

namespace Melon
{

namespace
{

auto detect_host_os() -> std::string
{
#if defined(_WIN32)
  return "windows";
#elif defined(__APPLE__)
  return "macos";
#elif defined(__linux__)
  return "linux";
#else
  return "unknown";
#endif
}

auto detect_host_arch() -> std::string
{
#if defined(__x86_64__) || defined(_M_X64)
  return "x86_64";
#elif defined(__aarch64__) || defined(_M_ARM64)
  return "arm64";
#elif defined(__arm__) || defined(_M_ARM)
  return "arm";
#elif defined(__i386__) || defined(_M_IX86)
  return "x86";
#else
  return "unknown";
#endif
}

//
// coerce a -D override string into the option's declared type.
//

auto coerce_override(const ConfigContext::OptionDecl& decl, const std::string& text)
  -> std::optional<Value>
{
  switch (decl.type)
  {
    case OptionType::Bool:
    {
      if (text == "true" || text == "on" || text == "1")
      {
        return Value{true};
      }

      if (text == "false" || text == "off" || text == "0")
      {
        return Value{false};
      }

      return std::nullopt;
    }

    case OptionType::Int:
    {
      std::int64_t parsed = 0;

      const auto conv = std::from_chars(text.data(), text.data() + text.size(), parsed);

      if (conv.ec != std::errc{} || conv.ptr != text.data() + text.size())
      {
        return std::nullopt;
      }

      return Value{parsed};
    }

    case OptionType::String:
      return Value{text};

    case OptionType::Choice:
    {
      for (const auto& choice : decl.choices)
      {
        if (choice == text)
        {
          return Value{text};
        }
      }

      return std::nullopt;
    }
  }

  return std::nullopt;
}

} // namespace

ConfigContext::ConfigContext()
    : host_os(detect_host_os()), host_arch(detect_host_arch())
{
}

auto ConfigContext::probes() -> ProbeEngine& { return m_probes; }

auto ConfigContext::declare_option(const std::string& name, OptionDecl decl, SourceSpan span,
                                   std::vector<Diagnostic>& diagnostics) -> bool
{
  if (m_options.contains(name) || m_variables.contains(name))
  {
    diagnostics.push_back(
      DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::DuplicateSymbolInScope)
        .primary(span, "option '" + name + "' is already declared")
        .help("options and variables share one flat scope; rename or remove the duplicate")
        .build());

    return false;
  }

  //
  // consume a matching -D override
  //

  for (const auto& [override_name, override_value] : m_overrides)
  {
    if (override_name != name)
    {
      continue;
    }

    m_consumed_overrides.insert(name);

    if (auto coerced = coerce_override(decl, override_value))
    {
      decl.value = *coerced;
    }
    else
    {
      diagnostics.push_back(
        DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::OptionOverrideTypeMismatch)
          .primary(span, "override '-D " + name + "=" + override_value +
                           "' does not match the option type")
          .help("check the declared type of option '" + name + "'")
          .build());

      return false;
    }
  }

  m_options.emplace(name, std::move(decl));

  return true;
}

auto ConfigContext::set_variable(const std::string& name, Value value, SourceSpan span,
                                 std::vector<Diagnostic>& diagnostics) -> bool
{
  if (m_options.contains(name) || m_variables.contains(name))
  {
    diagnostics.push_back(
      DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::DuplicateSymbolInScope)
        .primary(span, "'" + name + "' is already declared")
        .help("options and variables are constants; rename or remove the duplicate")
        .build());

    return false;
  }

  m_variables.emplace(name, std::move(value));

  return true;
}

auto ConfigContext::lookup(const std::string& name) const -> const Value*
{
  if (const auto found = m_variables.find(name); found != m_variables.end())
  {
    return &found->second;
  }

  if (const auto found = m_options.find(name); found != m_options.end())
  {
    return &found->second.value;
  }

  return nullptr;
}

auto ConfigContext::apply_overrides(std::vector<std::pair<std::string, std::string>> overrides)
  -> void
{
  m_overrides = std::move(overrides);
}

auto ConfigContext::finish_overrides(std::vector<Diagnostic>& diagnostics) -> void
{
  for (const auto& [name, value] : m_overrides)
  {
    if (!m_consumed_overrides.contains(name))
    {
      diagnostics.push_back(
        DiagnosticBuilder(DiagnosticSeverity::Error, DiagnosticCode::UnknownOptionOverride)
          .primary({}, "override '-D " + name + "=" + value +
                         "' does not match any declared option")
          .help("declare it with: option " + name + " : <type> = <default>")
          .build());
    }
  }
}

auto ConfigContext::set_dependency_found(const std::string& name, bool found) -> void
{
  m_dependencies[name] = found;
}

auto ConfigContext::dependency_found(const std::string& name) const -> std::optional<bool>
{
  if (const auto found = m_dependencies.find(name); found != m_dependencies.end())
  {
    return found->second;
  }

  return std::nullopt;
}

auto ConfigContext::set_generate_outputs(const std::string&             name,
                                         std::vector<std::string> outputs) -> void
{
  m_generates.emplace(name, std::move(outputs));
}

auto ConfigContext::generate_outputs(const std::string& name) const
  -> const std::vector<std::string>*
{
  if (const auto found = m_generates.find(name); found != m_generates.end())
  {
    return &found->second;
  }

  return nullptr;
}

} // namespace Melon
