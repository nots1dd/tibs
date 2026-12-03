#include <Melon/Support/Subprocess.hpp>

#include <array>
#include <cstdio>

namespace Melon
{

auto run_subprocess(const std::string& command) -> SubprocessResult
{
  SubprocessResult result;

  //
  // stderr is dropped: probe output (compiler banner noise, pkg-config
  // diagnostics) must never leak into the transpiler's own diagnostic stream.
  //

  const std::string quiet = command + " 2>/dev/null";

#if defined(_WIN32)
  auto* pipe = _popen(quiet.c_str(), "r");
#else
  auto* pipe = popen(quiet.c_str(), "r");
#endif

  if (!pipe)
  {
    return result;
  }

  std::array<char, 256> buffer{};

  while (fgets(buffer.data(), static_cast<int>(buffer.size()), pipe))
  {
    result.output += buffer.data();
  }

#if defined(_WIN32)
  const int status = _pclose(pipe);
#else
  const int status = pclose(pipe);
#endif

  //
  // pclose returns the wait status; on POSIX the exit code lives in the high
  // byte. A normal exit of N presents as (N << 8).
  //

#if defined(_WIN32)
  result.exit_code = status;
#else
  if (status != -1)
  {
    if ((status & 0x7f) == 0)
    {
      result.exit_code = (status >> 8) & 0xff;
    }
    else
    {
      result.exit_code = 128 + (status & 0x7f);
    }
  }
#endif

  return result;
}

} // namespace Melon
