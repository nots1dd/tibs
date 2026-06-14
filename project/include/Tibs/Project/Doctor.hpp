#pragma once

namespace Tibs::Project
{

//
// `tibs doctor` — inspects the host toolchain tibs leans on (compilers, build
// systems, linkers, ccache, clang-format/tidy, git) plus the tibs cache, and
// prints a grouped health report. Returns 1 if a *required* tool is missing
// (so it is usable as a CI gate), 0 otherwise.
//
class Doctor
{
public:
  static auto run() -> int;
};

} // namespace Tibs::Project
