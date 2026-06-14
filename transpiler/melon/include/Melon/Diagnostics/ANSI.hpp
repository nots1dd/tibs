#pragma once

namespace Melon::ANSI
{

constexpr const char* Reset = "\033[0m";

constexpr const char* Bold = "\033[1m";

constexpr const char* Dim = "\033[2m";

//
// foreground
//

constexpr const char* Black = "\033[30m";

constexpr const char* Red = "\033[31m";

constexpr const char* Green = "\033[32m";

constexpr const char* Yellow = "\033[33m";

constexpr const char* Blue = "\033[34m";

constexpr const char* Magenta = "\033[35m";

constexpr const char* Cyan = "\033[36m";

constexpr const char* White = "\033[97m";

constexpr const char* BrightBlack = "\033[90m";

//
// backgrounds
//

constexpr const char* BgRed = "\033[41m";

constexpr const char* BgGreen = "\033[42m";

constexpr const char* BgYellow = "\033[43m";

constexpr const char* BgBlue = "\033[44m";

constexpr const char* BgMagenta = "\033[45m";

constexpr const char* BgCyan = "\033[46m";

constexpr const char* BgWhite = "\033[107m";

} // namespace Melon::ANSI
