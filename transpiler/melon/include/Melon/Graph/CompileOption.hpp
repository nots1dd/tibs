#pragma once

#include <string>

#include <Melon/AST/PropertyNode.hpp>
#include <Melon/Lexer/SourceSpan.hpp>

namespace Melon
{

//
// raw compile-flag string (`-Wall`, `-fno-omit-frame-pointer`, …) tagged with
// the visibility the user requested. Distinct from Define so the CMake
// backend can route them through target_compile_options instead of
// target_compile_definitions.
//
struct CompileOption
{
  std::string value;

  Visibility visibility = Visibility::Default;

  SourceSpan span;
};

} // namespace Melon
