#include "core/source.h"

#include "core/expandvars.h"
#include "core/platform.h"

#include <cstring>

namespace source {

void add(Source_Map* map, const std::string& key, const std::string& label) {
    bool is_user = label == "User";
    for (Source& source : *map) {
        if (source.key != key) continue;
        if (is_user) source.is_user = true;
        return;
    }
    map->push_back({key, label, is_user});
}

const Source* find(const Source_Map& map, const std::string& key) {
    for (const Source& source : map) {
        if (source.key == key) return &source;
    }
    return nullptr;
}

// ---------------------------------------------------------------------------- Unix

struct Config_File {
    const char* path;
    const char* label;
};

static const Config_File ETC_FILES[] = {
    {"/etc/environment", "/etc/environment"},
    {"/etc/set-environment", "/etc/set-environment"},
    {"/etc/profile.d/apps-bin-path.sh", "/etc/profile.d/"},
};

// Relative to the home directory.
static const Config_File HOME_FILES[] = {
    {"/.profile", "~/.profile"},
    {"/.bash_profile", "~/.bash_profile"},
    {"/.bash_login", "~/.bash_login"},
    {"/.bashrc", "~/.bashrc"},
    {"/.zprofile", "~/.zprofile"},
    {"/.zshrc", "~/.zshrc"},
    {"/.cargo/env", "~/.cargo/env"},
    {"/.nimble/env", "~/.nimble/env"},
};

std::string expand_home(const std::string& s, const std::string& home) {
    if (s == "~") return home;
    if (starts_with(s, "~/")) return home + s.substr(1);
    std::string out;
    size_t i = 0;
    while (i < s.size()) {
        if (s.compare(i, 7, "${HOME}") == 0) {
            out += home;
            i += 7;
        } else if (s.compare(i, 5, "$HOME") == 0) {
            out += home;
            i += 5;
        } else {
            out += s[i];
            i++;
        }
    }
    return out;
}

static void add_directory(Source_Map* map, const std::string& path, const std::string& label) {
    std::string key = strip_trailing_slashes(path);
    add(map, key.empty() ? path : key, label); // "/" stays "/"
}

void parse_path_line(Source_Map* map, const std::string& line, const std::string& label, const std::string& home) {
    std::string value = trim(line);
    if (starts_with(value, "export PATH=")) {
        value = value.substr(strlen("export PATH="));
    } else if (starts_with(value, "PATH=")) {
        value = value.substr(strlen("PATH="));
    } else {
        return;
    }

    if (value.size() >= 2 && (value[0] == '"' || value[0] == '\'') && value.back() == value[0]) {
        value = value.substr(1, value.size() - 2);
    }
    size_t comment = value.find(" #");
    if (comment != std::string::npos) value.resize(comment);

    for (const std::string& part : split(value, ':')) {
        std::string segment = trim(part);
        if (segment.empty() || segment == "$PATH" || segment == "${PATH}" || segment == "$path") continue;
        // Other variables ($USER, ${XDG_STATE_HOME}...) come from the environment. If one isn't set
        // there, the path is unknown, so skip it.
        std::string expanded = expandvars::posix(expand_home(segment, home));
        if (expanded.empty() || contains(expanded, "$")) continue;
        add_directory(map, expanded, label);
    }
}

void parse_shell_config(Source_Map* map, const std::string& path, const std::string& label, const std::string& home) {
    std::string content;
    if (!platform::read_file(path, &content)) return;
    for (const std::string& line : split(content, '\n')) parse_path_line(map, line, label, home);
}

void parse_paths_file(Source_Map* map, const std::string& path, const std::string& label) {
    std::string content;
    if (!platform::read_file(path, &content)) return;
    for (const std::string& line : split(content, '\n')) {
        std::string segment = trim(line);
        if (segment.empty() || segment[0] == '#') continue;
        add_directory(map, segment, label);
    }
}

static Source_Map load_unix() {
    Source_Map map;
    std::string home;
    platform::get_env("HOME", &home);
    home = strip_trailing_slashes(home);

    // macOS builds its default PATH from these, in this order.
    parse_paths_file(&map, "/etc/paths", "/etc/paths");
    for (const std::string& name : platform::list_dir("/etc/paths.d")) {
        std::string path = "/etc/paths.d/" + name;
        parse_paths_file(&map, path, path);
    }
    for (const Config_File& file : ETC_FILES) parse_shell_config(&map, file.path, file.label, home);
    for (const Config_File& file : HOME_FILES) parse_shell_config(&map, home + file.path, file.label, home);
    return map;
}

// ---------------------------------------------------------------------------- Windows

static void add_registry_segments(Source_Map* map, const String_List& segments, const char* label) {
    for (const std::string& segment : segments) {
        std::string key = to_lower_ascii(strip_trailing_seps_win(expandvars::windows(segment)));
        if (!key.empty()) add(map, key, label);
    }
}

static Source_Map load_windows() {
    Source_Map map;
    add_registry_segments(&map, platform::read_system_path(), "System");
    add_registry_segments(&map, platform::read_user_path(), "User");
    return map;
}

Source_Map load() { return ON_WINDOWS ? load_windows() : load_unix(); }

} // namespace source
