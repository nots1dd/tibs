#pragma once

#include <ostream>

#include <Melon/Lexer/Token.hpp>

namespace Melon
{

auto print_token(std::ostream& stream, const Token& token) -> void;

} // namespace Melon
