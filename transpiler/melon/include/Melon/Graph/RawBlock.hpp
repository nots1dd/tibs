#pragma once

#include <string>

#include <Melon/Lexer/SourceSpan.hpp>

namespace Melon
{

//
// a verbatim backend-syntax block, tagged with the backend it belongs to.
// Emitted only when the selected backend matches the tag.
//

struct RawBlock
{
  std::string backend_tag;

  std::string code;

  SourceSpan span;
};

} // namespace Melon
