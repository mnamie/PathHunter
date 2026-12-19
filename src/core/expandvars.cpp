#include "core/expandvars.h"

#include "core/platform.h"

namespace expandvars {

static bool is_word_char(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}

// The variable's value, or `original` (the text that refers to it) if it isn't set.
static std::string value_or(const std::string& name, const std::string& original, Lookup lookup) {
    std::string value;
    return lookup(name, &value) ? value : original;
}

// Expands the "$NAME" or "${NAME}" at s[i], appending it to `out`. Returns the index after it, or
// `i` if there's no reference there.
static size_t expand_dollar(const std::string& s, size_t i, bool allow_hyphen, Lookup lookup, std::string* out) {
    size_t start = i + 1;
    if (start < s.size() && s[start] == '{') {
        size_t close = s.find('}', start);
        if (close == std::string::npos) { // never closed: the rest stays as it is
            *out += s.substr(i);
            return s.size();
        }
        *out += value_or(s.substr(start + 1, close - start - 1), s.substr(i, close + 1 - i), lookup);
        return close + 1;
    }
    size_t end = start;
    while (end < s.size() && (is_word_char(s[end]) || (allow_hyphen && s[end] == '-'))) end++;
    if (end == start) return i;
    *out += value_or(s.substr(start, end - start), s.substr(i, end - i), lookup);
    return end;
}

std::string posix(const std::string& s, Lookup lookup) {
    std::string out;
    size_t i = 0;
    while (i < s.size()) {
        if (s[i] == '$') {
            size_t end = expand_dollar(s, i, false, lookup, &out);
            if (end > i) {
                i = end;
                continue;
            }
        }
        out += s[i];
        i++;
    }
    return out;
}

std::string windows(const std::string& s, Lookup lookup) {
    std::string out;
    size_t i = 0;
    while (i < s.size()) {
        char c = s[i];
        if ((c == '%' || c == '$') && i + 1 < s.size() && s[i + 1] == c) { // "%%" or "$$"
            out += c;
            i += 2;
            continue;
        }
        if (c == '\'' || c == '%') {
            size_t close = s.find(c, i + 1);
            size_t end = close == std::string::npos ? s.size() : close + 1;
            std::string text = s.substr(i, end - i);
            // Quoted text stays as it is, and so does a '%' without a closing one.
            bool is_reference = c == '%' && close != std::string::npos;
            out += is_reference ? value_or(s.substr(i + 1, close - i - 1), text, lookup) : text;
            i = end;
            continue;
        }
        if (c == '$') {
            size_t end = expand_dollar(s, i, true, lookup, &out);
            if (end > i) {
                i = end;
                continue;
            }
        }
        out += c;
        i++;
    }
    return out;
}

std::string posix(const std::string& s) { return posix(s, platform::get_env); }
std::string windows(const std::string& s) { return windows(s, platform::get_env); }

} // namespace expandvars
