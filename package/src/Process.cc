#include <Tibs/Process.hpp>

#include <array>
#include <chrono>
#include <cstring>
#include <sstream>

#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

#include <Melon/Diagnostics/ANSI.hpp>

#include <Tibs/Console.hpp>
#include <Tibs/Error.hpp>

extern char** environ;

namespace Tibs::Process
{

namespace
{

//
// Write a raw escape to the inherited stdout/stderr fds. The child inherits
// these descriptors, so a dark-gray SGR written here tints everything the child
// emits until we write the reset after it exits.
//
auto emit_sgr(const char* code) -> void
{
  if (code == nullptr || code[0] == '\0')
  {
    return;
  }

  const auto length = std::strlen(code);

  [[maybe_unused]] auto out = ::write(STDOUT_FILENO, code, length);
  [[maybe_unused]] auto err = ::write(STDERR_FILENO, code, length);
}

auto build_argv(const std::vector<std::string>& args) -> std::vector<char*>
{
  std::vector<char*> argv;
  argv.reserve(args.size() + 1);

  for (const auto& arg : args)
  {
    argv.push_back(const_cast<char*>(arg.c_str()));
  }

  argv.push_back(nullptr);

  return argv;
}

auto wait_for(pid_t pid) -> int
{
  int status = 0;

  while (waitpid(pid, &status, 0) < 0)
  {
    if (errno != EINTR)
    {
      return -1;
    }
  }

  if (WIFEXITED(status))
  {
    return WEXITSTATUS(status);
  }

  if (WIFSIGNALED(status))
  {
    return 128 + WTERMSIG(status);
  }

  return -1;
}

} // namespace

auto run(const std::vector<std::string>& args, const std::optional<std::filesystem::path>& cwd,
         bool dim) -> Result
{
  if (args.empty())
  {
    throw TibsError("Process::run called with no arguments");
  }

  const bool tint = dim && Console::colors_enabled();

  if (tint)
  {
    emit_sgr(Console::dim_code());
  }

  //
  // fork so we can chdir in the child without disturbing the parent's cwd.
  //
  const pid_t pid = fork();

  if (pid < 0)
  {
    if (tint)
    {
      emit_sgr(Console::reset_code());
    }

    return {.exit_code = -1, .output = {}};
  }

  if (pid == 0)
  {
    if (cwd.has_value())
    {
      if (chdir(cwd->c_str()) != 0)
      {
        _exit(127);
      }
    }

    auto argv = build_argv(args);
    execvp(argv[0], argv.data());

    _exit(127); // execvp only returns on failure
  }

  const int code = wait_for(pid);

  if (tint)
  {
    emit_sgr(Console::reset_code());
  }

  return {.exit_code = code, .output = {}};
}

auto capture(const std::vector<std::string>& args, const std::optional<std::filesystem::path>& cwd)
  -> Result
{
  if (args.empty())
  {
    throw TibsError("Process::capture called with no arguments");
  }

  std::array<int, 2> pipe_fds{};

  if (pipe(pipe_fds.data()) != 0)
  {
    return {.exit_code = -1, .output = {}};
  }

  const pid_t pid = fork();

  if (pid < 0)
  {
    close(pipe_fds[0]);
    close(pipe_fds[1]);

    return {.exit_code = -1, .output = {}};
  }

  if (pid == 0)
  {
    close(pipe_fds[0]);
    dup2(pipe_fds[1], STDOUT_FILENO);
    close(pipe_fds[1]);

    if (cwd.has_value())
    {
      if (chdir(cwd->c_str()) != 0)
      {
        _exit(127);
      }
    }

    auto argv = build_argv(args);
    execvp(argv[0], argv.data());

    _exit(127);
  }

  close(pipe_fds[1]);

  std::string        output;
  std::array<char, 4096> buffer{};
  ssize_t            count = 0;

  while ((count = read(pipe_fds[0], buffer.data(), buffer.size())) > 0)
  {
    output.append(buffer.data(), static_cast<std::size_t>(count));
  }

  close(pipe_fds[0]);

  return {.exit_code = wait_for(pid), .output = std::move(output)};
}

namespace
{

//
// Render the spinner frame in place: "\r" to the line start, the rail lead (when
// a build rail is open), an animated marker, the column-aligned verb, the detail
// and a dim elapsed counter. No newline — the next tick overwrites it.
//
auto draw_spinner(std::size_t frame, std::string_view verb, std::string_view detail,
                  double elapsed) -> void
{
  std::ostringstream seconds;
  seconds.setf(std::ios::fixed);
  seconds.precision(1);
  seconds << elapsed << 's';

  std::cerr << "\r\033[2K" // carriage return + clear the whole line
            << "  " << Console::rail_lead()
            << Console::paint(Melon::ANSI::Blue, Console::glyph::spinner(frame)) << ' '
            << Console::paint(Melon::ANSI::Blue, verb) << Console::verb_pad(verb) << detail << ' '
            << Console::dim("(" + seconds.str() + ")") << std::flush;
}

} // namespace

auto run_with_progress(const std::vector<std::string>& args,
                       const std::optional<std::filesystem::path>& cwd, std::string_view verb,
                       std::string_view detail) -> Result
{
  if (args.empty())
  {
    throw TibsError("Process::run_with_progress called with no arguments");
  }

  //
  // No TTY to animate on (piped, CI, redirected): fall back to a single static
  // status line and stream the child's output dimmed, like every other step.
  //
  if (isatty(STDERR_FILENO) == 0)
  {
    Console::status(verb, detail, Melon::ANSI::Blue, Console::glyph::download());

    return run(args, cwd, /*dim=*/true);
  }

  std::array<int, 2> pipe_fds{};

  if (pipe(pipe_fds.data()) != 0)
  {
    return {.exit_code = -1, .output = {}};
  }

  const pid_t pid = fork();

  if (pid < 0)
  {
    close(pipe_fds[0]);
    close(pipe_fds[1]);

    return {.exit_code = -1, .output = {}};
  }

  if (pid == 0)
  {
    close(pipe_fds[0]);
    dup2(pipe_fds[1], STDOUT_FILENO);
    dup2(pipe_fds[1], STDERR_FILENO);
    close(pipe_fds[1]);

    if (cwd.has_value())
    {
      if (chdir(cwd->c_str()) != 0)
      {
        _exit(127);
      }
    }

    auto argv = build_argv(args);
    execvp(argv[0], argv.data());

    _exit(127);
  }

  close(pipe_fds[1]);

  // Non-blocking reads so the animation keeps ticking while the child works.
  fcntl(pipe_fds[0], F_SETFL, O_NONBLOCK);

  std::string            output;
  std::array<char, 4096> buffer{};

  const auto start = std::chrono::steady_clock::now();
  std::size_t frame = 0;
  int         status = 0;

  while (true)
  {
    for (ssize_t count = read(pipe_fds[0], buffer.data(), buffer.size()); count > 0;
         count         = read(pipe_fds[0], buffer.data(), buffer.size()))
    {
      output.append(buffer.data(), static_cast<std::size_t>(count));
    }

    if (waitpid(pid, &status, WNOHANG) == pid)
    {
      break;
    }

    const std::chrono::duration<double> elapsed = std::chrono::steady_clock::now() - start;
    draw_spinner(frame++, verb, detail, elapsed.count());

    usleep(90'000); // ~11 fps
  }

  // Drain whatever is still buffered in the pipe now the child has exited.
  for (ssize_t count = read(pipe_fds[0], buffer.data(), buffer.size()); count > 0;
       count         = read(pipe_fds[0], buffer.data(), buffer.size()))
  {
    output.append(buffer.data(), static_cast<std::size_t>(count));
  }

  close(pipe_fds[0]);

  // Erase the spinner line; the caller-visible final state is the status line.
  std::cerr << "\r\033[2K";

  const int code = WIFEXITED(status) ? WEXITSTATUS(status) : (WIFSIGNALED(status) ? 128 + WTERMSIG(status) : -1);

  if (code == 0)
  {
    Console::status(verb, detail, Melon::ANSI::Blue, Console::glyph::download());
  }

  return {.exit_code = code, .output = std::move(output)};
}

} // namespace Tibs::Process
