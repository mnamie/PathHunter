// The audit report `ph` prints.
#pragma once

#include "core/audit.h"

namespace display {

std::string render(const std::vector<audit::Path_Entry>& entries, bool no_color, bool only_dead);

// ---------------------------------------------------------------------------- parts, for the tests
// Widths are in characters.

// Shortens `s` to at most `max`, ending in "…" when cut.
std::string truncate(const std::string& s, int max);
std::string pad_right(const std::string& s, int width);
std::string detail(const audit::Path_Entry& entry);

} // namespace display
