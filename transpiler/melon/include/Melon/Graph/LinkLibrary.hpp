#pragma once

#include <string>

#include <Melon/AST/PropertyNode.hpp>
#include <Melon/Lexer/SourceSpan.hpp>

namespace Melon
{

//
// raw library name to pass to `target_link_libraries`. Distinct from
// Dependency because it does not resolve to a Melon-declared target — the
// value goes straight to CMake as a system library, imported target name, or
// generator-expression string.
//
struct LinkLibrary
{
  std::string value;

  Visibility visibility = Visibility::Default;

  SourceSpan span;
};

} // namespace Melon
