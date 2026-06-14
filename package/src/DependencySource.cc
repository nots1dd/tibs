#include <Tibs/Package/DependencySource.hpp>

#include <optional>

namespace Tibs::Package
{

auto to_string(SourceKind kind) -> std::string_view
{
  switch (kind)
  {
    case SourceKind::Git:    return "git";
    case SourceKind::Path:   return "path";
    case SourceKind::System: return "system";
    case SourceKind::Conan:  return "conan";
    case SourceKind::Vcpkg:  return "vcpkg";
  }

  return "unknown";
}

auto from_string(std::string_view tag) -> std::optional<SourceKind>
{
  if (tag == "git") return SourceKind::Git;
  if (tag == "path") return SourceKind::Path;
  if (tag == "system") return SourceKind::System;
  if (tag == "conan") return SourceKind::Conan;
  if (tag == "vcpkg") return SourceKind::Vcpkg;

  return std::nullopt;
}

} // namespace Tibs::Package
