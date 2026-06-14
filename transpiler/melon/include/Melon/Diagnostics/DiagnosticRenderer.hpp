#pragma once

#include <ostream>

#include <Melon/Diagnostics/Diagnostic.hpp>
#include <Melon/Diagnostics/DiagnosticRenderOptions.hpp>
#include <Melon/Diagnostics/SourceManager.hpp>

namespace Melon
{

class DiagnosticRenderer
{
public:
  static void render(std::ostream& stream, const Diagnostic& diagnostic,
                     const SourceManager&           source_manager,
                     const DiagnosticRenderOptions& options = {});
};

} // namespace Melon
