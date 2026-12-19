// The audit: splits a PATH and says what is wrong with each entry.
#pragma once

#include "core/source.h"

namespace audit {

enum Entry_State {
    ENTRY_OK,
    ENTRY_SYMLINK, // to a directory, so fine
    ENTRY_DUPLICATE,
    ENTRY_DEAD,     // nothing there
    ENTRY_FILE,     // a file, not a directory
    ENTRY_DANGLING, // a link to nothing, or to a file
    ENTRY_EMPTY,    // means the current directory: a security risk
};

struct Path_Entry {
    std::string path; // as written in PATH
    Entry_State state = ENTRY_OK;
    std::string source;      // where it was set, or empty if unknown
    std::string link_target; // for ENTRY_SYMLINK
    int duplicate_index = 0; // for ENTRY_DUPLICATE: 1 for the second occurrence, 2 for the third...
};

// Dead, dangling or a file: no program can be found there.
bool is_dead(Entry_State state);
std::vector<Path_Entry> scan(const source::Source_Map& sources, const std::string& path);
// Keeps "/" and drive roots ("C:\").
std::string strip_trailing_sep(const std::string& path);

} // namespace audit
