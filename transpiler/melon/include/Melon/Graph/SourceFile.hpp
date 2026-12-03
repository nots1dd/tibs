#pragma once

#include <filesystem>

#include <Melon/Lexer/SourceSpan.hpp>

namespace Melon
{

struct SourceFile
{
  std::filesystem::path path;

  //
  // true when the file is produced by a `generate` block: it does not exist
  // yet at transpile time, so filesystem validation skips it.
  //

  bool generated = false;

  SourceSpan span;
};

} // namespace Melon
