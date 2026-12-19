#include "core/audit.h"

#include "core/platform.h"

namespace audit {

bool is_dead(Entry_State state) {
    return state == ENTRY_DEAD || state == ENTRY_DANGLING || state == ENTRY_FILE;
}

std::string strip_trailing_sep(const std::string& path) {
    if (ON_WINDOWS) {
        bool is_drive_root = path.size() == 3 && path[1] == ':';
        return is_drive_root ? path : strip_trailing_seps_win(path);
    }
    std::string stripped = strip_trailing_slashes(path);
    return stripped.empty() ? path : stripped;
}

static Entry_State state_of(platform::File_Kind kind) {
    switch (kind) {
    case platform::FILE_DIRECTORY: return ENTRY_OK;
    case platform::FILE_REGULAR: return ENTRY_FILE;
    case platform::FILE_LINK_TO_DIRECTORY: return ENTRY_SYMLINK;
    case platform::FILE_LINK_BROKEN: return ENTRY_DANGLING;
    case platform::FILE_MISSING:
    case platform::FILE_OTHER: break;
    }
    return ENTRY_DEAD;
}

// macOS puts these in PATH (through /etc/paths.d/10-cryptex) for system updates it mounts there when
// it needs to. They are usually missing, which is normal, so the audit leaves them out.
static bool is_macos_managed(const std::string& path) {
#ifdef __APPLE__
    return starts_with(path, "/var/run/com.apple.security.cryptexd/");
#else
    (void)path;
    return false;
#endif
}

std::vector<Path_Entry> scan(const source::Source_Map& sources, const std::string& path) {
    std::vector<Path_Entry> entries;
    String_List seen; // the key of every entry so far

    for (const std::string& segment : split(path, PATH_SEP)) {
        Path_Entry entry;
        if (segment.empty()) {
            entry.path = "(empty entry)";
            entry.state = ENTRY_EMPTY;
            entries.push_back(entry);
            continue;
        }
        if (is_macos_managed(segment)) continue;

        std::string normalized = strip_trailing_sep(segment);
        std::string key = ON_WINDOWS ? to_lower_ascii(normalized) : normalized;
        const source::Source* source = source::find(sources, key);

        entry.path = segment;
        if (source) entry.source = source->label;
        for (const std::string& other : seen) {
            if (other == key) entry.duplicate_index++;
        }
        seen.push_back(key);

        if (entry.duplicate_index > 0) {
            entry.state = ENTRY_DUPLICATE;
            // When both registry values have it, the User one is the redundant copy.
            if (source && source->is_user) entry.source = "User";
        } else {
            entry.state = state_of(platform::file_kind(normalized));
            if (entry.state == ENTRY_SYMLINK) entry.link_target = platform::read_link(normalized);
        }
        entries.push_back(entry);
    }
    return entries;
}

} // namespace audit
