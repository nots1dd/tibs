#pragma once

#include <string>

#include <Melon/Lexer/Token.hpp>

namespace Melon
{

auto token_to_debug_string(const Token& token) -> std::string;

} // namespace Melon
