// Ports of CPython 3.13's posixpath.expandvars and ntpath.expandvars, checked against the real
// interpreter. References to variables that aren't set stay in the output as they are.
//
// These scanners match exactly what CPython's patterns do, odd cases included:
//   POSIX:   \$(\w+|\{[^}]*\}?)
//   Windows: '[^']*'?|%(%|[^%]*%?)|\$(\$|[-\w]+|\{[^}]*\}?)
// The clean-up's duplicate detection relies on those cases, so check any change against CPython.
#pragma once

#include "core/common.h"

namespace expandvars {

// Finds a variable's value. False if it isn't set.
typedef bool (*Lookup)(const std::string& name, std::string* value);

// With the process environment.
std::string posix(const std::string& s);
std::string windows(const std::string& s);
// With another lookup, for tests.
std::string posix(const std::string& s, Lookup lookup);
std::string windows(const std::string& s, Lookup lookup);

} // namespace expandvars
