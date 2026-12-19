// Small string helpers every module uses.
#pragma once

#include <string>
#include <vector>

typedef std::vector<std::string> String_List;

// printf into a std::string.
std::string str_fmt(const char* format, ...);

bool starts_with(const std::string& s, const char* prefix);
bool contains(const std::string& s, const char* part);
bool contains(const String_List& list, const std::string& s);

// Without leading and trailing spaces, tabs and newlines.
std::string trim(const std::string& s);
// Without any trailing '/' (or '\\' too, for the Windows one).
std::string strip_trailing_slashes(const std::string& s);
std::string strip_trailing_seps_win(const std::string& s);
// Lowercases A-Z only.
std::string to_lower_ascii(const std::string& s);

// The parts between each `sep`. An empty string gives one empty part.
String_List split(const std::string& s, char sep);
std::string join(const String_List& parts, const char* sep);

// Length in characters (code points), not bytes.
int utf8_length(const std::string& s);
// The first `count` characters.
std::string utf8_prefix(const std::string& s, int count);
