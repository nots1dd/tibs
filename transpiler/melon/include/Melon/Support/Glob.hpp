#pragma once

#include <filesystem>
#include <string_view>
#include <vector>

namespace Melon
{

//
// Glob pattern engine. Used by GlobExpansionPass to resolve patterns like
// "src/*.cc" or "include/**/*.hpp" into concrete file lists at semantic time,
// so backends never have to know about globbing (no CMake file(GLOB), no
// Ninja-side wildcard rules — they just see the resolved list).
//
// Supported wildcards:
//
//   *   matches any run of characters inside a single path segment (i.e.
//       does not cross a '/')
//   ?   matches exactly one character inside a single path segment
//   **  matches zero or more path segments. Must be its own segment in the
//       pattern (e.g. "src/**/*.cc" works, "src/foo**bar/x.cc" does not)
//
// Square brackets ([abc]) and brace alternation ({a,b}) are not supported.
// If we add them later, the language-level docs (Language.md §5.1) should
// grow a corresponding row.
//

[[nodiscard]]
auto is_glob_pattern(std::string_view path) -> bool;

//
// expand a pattern relative to its already-rooted form into the matching
// regular-file paths on disk. `pattern` is the post-normalisation absolute
// path produced by GraphNormalizationPass — i.e. it may already start with
// a directory prefix that contains no glob characters, and only the tail
// segments hold the wildcards. Returns matches sorted lexicographically so
// generated output stays deterministic across filesystem iteration orders.
//
// Non-glob inputs return a single-element vector containing the input
// itself (no filesystem touch); callers that want existence checking should
// run FilesystemValidationPass after expansion.
//

[[nodiscard]]
auto expand_glob(const std::filesystem::path& pattern) -> std::vector<std::filesystem::path>;

} // namespace Melon
