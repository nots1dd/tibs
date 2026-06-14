#pragma once

namespace Tibs
{

//
// Top-level CLI entry point for the tibs tool. Owns the CLI11 app, registers
// every subcommand and dispatches to the project/package layers. Mirrors the
// structure of melon's CLIApplication so the two tools feel consistent.
//

class TibsApplication
{
public:
  auto run(int argc, char** argv) -> int;
};

} // namespace Tibs
