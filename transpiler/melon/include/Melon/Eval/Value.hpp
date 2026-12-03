#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace Melon
{

//
// the configure-step value universe. Arrays are string arrays: element-level
// scalars stringify on evaluation (numbers decimal, booleans true/false),
// which matches where arrays flow (sources, flags, deps).
//

using Value = std::variant<bool, std::int64_t, std::string, std::vector<std::string>>;

[[nodiscard]]
auto value_type_name(const Value& value) -> std::string_view;

//
// truthiness in condition position: empty string/array is false, 0 is false.
//

[[nodiscard]]
auto value_truthy(const Value& value) -> bool;

//
// render to text for interpolation and message output: strings verbatim,
// booleans as true/false, numbers decimal, arrays space-joined.
//

[[nodiscard]]
auto value_render(const Value& value) -> std::string;

//
// typed equality. Numbers compare numerically; strings and booleans by
// value. Cross-type comparisons return nullopt (caller emits S015).
//

[[nodiscard]]
auto value_equals(const Value& left, const Value& right) -> std::optional<bool>;

//
// ordering for `<`/`>`/`<=`/`>=`: numbers numerically; strings that both
// look like versions (\d+(\.\d+)*) compare component-wise; anything else is
// nullopt (caller emits S015).
//

[[nodiscard]]
auto value_compare(const Value& left, const Value& right) -> std::optional<int>;

} // namespace Melon
