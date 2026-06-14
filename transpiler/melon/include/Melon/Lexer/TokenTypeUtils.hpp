#pragma once

#include <string_view>

#include <Melon/Lexer/TokenType.hpp>

namespace Melon
{

auto token_type_to_string(TokenType type) -> std::string_view;

}
