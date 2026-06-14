#include <iostream>

#include <Melon/CLI/Commands/Explain.hpp>
#include <Melon/Diagnostics/DiagnosticFilter.hpp>
#include <Melon/Diagnostics/ErrorCodes.hpp>

namespace Melon
{

auto run_explain_command(const CLIContext& context) -> int
{
  const auto code = DiagnosticFilter::parse_code(context.explain_code);

  if (!code)
  {
    std::cerr << "melon: unknown diagnostic code '" << context.explain_code << "'\n";

    std::cerr << "       codes are uppercase letter+digits, e.g. L001, E022, S009, G003, B003, "
                 "P001\n";

    return 2;
  }

  const auto info = diagnostic_code_info(*code);

  std::cout << '[' << info.code << "] " << info.title << "\n\n";

  std::cout << info.description << '\n';

  return 0;
}

} // namespace Melon
