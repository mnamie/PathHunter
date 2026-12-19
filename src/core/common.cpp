#include "core/common.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>

std::string str_fmt(const char* format, ...) {
    va_list args;
    va_start(args, format);
    va_list args_copy;
    va_copy(args_copy, args);
    int length = vsnprintf(nullptr, 0, format, args);
    va_end(args);

    std::string out;
    if (length > 0) {
        out.resize(length + 1); // vsnprintf also writes a NUL
        vsnprintf(&out[0], out.size(), format, args_copy);
        out.resize(length);
    }
    va_end(args_copy);
    return out;
}

bool starts_with(const std::string& s, const char* prefix) { return s.compare(0, strlen(prefix), prefix) == 0; }

bool contains(const std::string& s, const char* part) { return s.find(part) != std::string::npos; }

bool contains(const String_List& list, const std::string& s) {
    for (const std::string& item : list) {
        if (item == s) return true;
    }
    return false;
}

std::string trim(const std::string& s) {
    const char* whitespace = " \t\r\n";
    size_t first = s.find_first_not_of(whitespace);
    if (first == std::string::npos) return "";
    size_t last = s.find_last_not_of(whitespace);
    return s.substr(first, last - first + 1);
}

// find_last_not_of gives npos (-1) when there is nothing to keep, so + 1 makes it 0.
std::string strip_trailing_slashes(const std::string& s) { return s.substr(0, s.find_last_not_of('/') + 1); }
std::string strip_trailing_seps_win(const std::string& s) { return s.substr(0, s.find_last_not_of("/\\") + 1); }

std::string to_lower_ascii(const std::string& s) {
    std::string out = s;
    for (char& c : out) {
        if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    }
    return out;
}

String_List split(const std::string& s, char sep) {
    String_List parts;
    size_t start = 0;
    while (true) {
        size_t end = s.find(sep, start);
        if (end == std::string::npos) break;
        parts.push_back(s.substr(start, end - start));
        start = end + 1;
    }
    parts.push_back(s.substr(start));
    return parts;
}

std::string join(const String_List& parts, const char* sep) {
    std::string out;
    for (size_t i = 0; i < parts.size(); i++) {
        if (i > 0) out += sep;
        out += parts[i];
    }
    return out;
}

// Every byte of a UTF-8 character but the first looks like 10xxxxxx.
static bool is_char_start(char c) { return (c & 0xC0) != 0x80; }

int utf8_length(const std::string& s) {
    int count = 0;
    for (char c : s) {
        if (is_char_start(c)) count++;
    }
    return count;
}

std::string utf8_prefix(const std::string& s, int count) {
    int seen = 0;
    for (size_t i = 0; i < s.size(); i++) {
        if (!is_char_start(s[i])) continue;
        if (seen == count) return s.substr(0, i);
        seen++;
    }
    return s;
}
