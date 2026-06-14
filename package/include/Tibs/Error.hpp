#pragma once

#include <stdexcept>
#include <string>

namespace Tibs
{

//
// Single error type for the tibs tooling. Carries a human-facing message that
// the CLI prints through the shared Console error path. Resolver/manifest/build
// failures all surface as this; the CLI turns it into a non-zero exit code.
//
class TibsError : public std::runtime_error
{
public:
  explicit TibsError(const std::string& message) : std::runtime_error(message) {}
};

} // namespace Tibs
