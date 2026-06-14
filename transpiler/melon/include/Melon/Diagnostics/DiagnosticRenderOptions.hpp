#pragma once

namespace Melon
{

struct DiagnosticRenderOptions
{
  bool color = true;
  bool unicode = true;
  bool show_error_codes = true;
  bool show_fixits = true;
  bool compact = false;
};

} // namespace Melon
