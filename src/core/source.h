// Where each PATH entry was set: a shell config file on Unix, a registry value on Windows.
#pragma once

#include "core/common.h"

namespace source {

struct Source {
    std::string key;   // the normalized path (lowercase on Windows, no trailing separator)
    std::string label; // the first place that set it: "~/.bashrc", "System"...
    bool is_user;      // also set in the User registry value, even if `label` says "System"
};

typedef std::vector<Source> Source_Map;

// The first label added for a key stays.
void add(Source_Map* map, const std::string& key, const std::string& label);
// Null if nothing set it.
const Source* find(const Source_Map& map, const std::string& key);
// Everything this system's config files or registry set.
Source_Map load();

// ---------------------------------------------------------------------------- parsing, for load and the tests

// Expands only a leading "~", and $HOME or ${HOME} anywhere.
std::string expand_home(const std::string& s, const std::string& home);
// Adds the directories of a "PATH=..." or "export PATH=..." line. Other lines do nothing.
void parse_path_line(Source_Map* map, const std::string& line, const std::string& label, const std::string& home);
void parse_shell_config(Source_Map* map, const std::string& path, const std::string& label, const std::string& home);
// A file with one directory per line, like /etc/paths.
void parse_paths_file(Source_Map* map, const std::string& path, const std::string& label);

} // namespace source
