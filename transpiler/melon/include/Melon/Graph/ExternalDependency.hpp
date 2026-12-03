#pragma once

#include <optional>
#include <string>
#include <vector>

#include <Melon/Lexer/SourceSpan.hpp>

namespace Melon
{

//
// an external dependency after transpile-time resolution. System
// dependencies carry pkg-config results; fetched dependencies carry their
// source directory. `links` are the names placed on a consumer's link line
// (default `<name>::<name>` for meta backends when empty).
//

struct ExternalDependency
{
  std::string name;

  std::string package;

  bool required = true;

  std::optional<std::string> version_constraint;

  std::vector<std::string> components;

  std::vector<std::string> links;

  //
  // fetch spec
  //

  bool fetched = false;

  std::string fetch_git;
  std::string fetch_url;
  std::string fetch_tag;
  std::string fetch_hash;

  //
  // resolution results
  //

  bool found = false;

  std::string version;

  std::vector<std::string> cflags;

  std::vector<std::string> libraries;

  std::string source_dir;

  SourceSpan span;
};

} // namespace Melon
