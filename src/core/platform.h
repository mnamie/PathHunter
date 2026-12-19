// Everything that talks to the operating system: environment, files, console and (on Windows) the
// registry. platform_win.cpp and platform_posix.cpp each implement all of it; what doesn't exist on
// POSIX does nothing there. Strings are UTF-8 everywhere; the Windows side converts to and from
// UTF-16.
#pragma once

#include "core/common.h"

#ifdef _WIN32
const bool ON_WINDOWS = true;
const char PATH_SEP = ';';
#else
const bool ON_WINDOWS = false;
const char PATH_SEP = ':';
#endif

namespace platform {

enum File_Kind {
    FILE_MISSING,
    FILE_DIRECTORY,
    FILE_REGULAR,
    FILE_LINK_TO_DIRECTORY, // a symlink, or on Windows any reparse point (junctions too)
    FILE_LINK_BROKEN,       // a link to nothing, or to something that isn't a directory
    FILE_OTHER,             // a device, socket...
};

// ---------------------------------------------------------------------------- environment and files

// False if the variable isn't set. `value` is then left alone.
bool get_env(const std::string& name, std::string* value);
File_Kind file_kind(const std::string& path);
// The target a link points at, as written in the link, or "(resolved)" if it can't be read.
std::string read_link(const std::string& path);
// The whole file, or false if it can't be read.
bool read_file(const std::string& path, std::string* out);
// Names of the files in a directory, sorted. Always empty on Windows, where nothing needs it.
String_List list_dir(const std::string& path);
// Shows a folder in the system's file manager.
void open_folder(const std::string& path);
// Lowercase, for case-insensitive searches. Only A-Z on POSIX.
std::string to_lower(const std::string& s);

// ---------------------------------------------------------------------------- console

// Whether stdout is a terminal that shows ANSI colors (turning them on if needed).
bool setup_console();
// Writes text to stdout as it is: no "\r\n" translation, and readable in a Windows console whatever
// its code page. False on an error; a closed pipe (`ph | head`) doesn't count as one.
bool write_stdout(const std::string& text);
bool write_stderr(const std::string& text);
// For a program without a console: a message box on Windows, stderr elsewhere.
void show_error(const std::string& message);

// ---------------------------------------------------------------------------- Windows PATH

bool is_admin();
// The registry PATH values split at ';', with %VARIABLES% unexpanded. Blank segments are left out.
String_List read_user_path();
String_List read_system_path();
bool write_user_path(const String_List& segments);
bool write_system_path(const String_List& segments);
// Tells running programs (Explorer, mainly) that the environment changed.
void broadcast_env_change();

} // namespace platform
