#pragma once

#include <string>

#include <Melon/AST/LiteralNode.hpp>

namespace Melon
{

auto literal_type_name(const LiteralNode& literal) -> std::string;

auto literal_to_string(const LiteralNode& literal) -> std::string;

auto literal_is_string(const LiteralNode& literal) -> bool;

auto literal_is_integer(const LiteralNode& literal) -> bool;

auto literal_is_boolean(const LiteralNode& literal) -> bool;

auto literal_as_string(const LiteralNode& literal) -> const std::string&;

auto literal_as_integer(const LiteralNode& literal) -> int64_t;

auto literal_as_boolean(const LiteralNode& literal) -> bool;

} // namespace Melon
