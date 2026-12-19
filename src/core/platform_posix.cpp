#ifndef _WIN32

#include "core/platform.h"

#include <cerrno>
#include <climits>
#include <csignal>
#include <cstdlib>
#include <dirent.h>
#include <fcntl.h>
#include <spawn.h>
#include <sys/stat.h>
#include <unistd.h>

extern char** environ;

namespace platform {

// ---------------------------------------------------------------------------- environment and files

bool get_env(const std::string& name, std::string* value) {
    const char* found = getenv(name.c_str());
    if (!found) return false;
    *value = found;
    return true;
}

File_Kind file_kind(const std::string& path) {
    struct stat info;
    if (lstat(path.c_str(), &info) != 0) return FILE_MISSING;
    if (S_ISLNK(info.st_mode)) {
        bool ok = stat(path.c_str(), &info) == 0;
        return ok && S_ISDIR(info.st_mode) ? FILE_LINK_TO_DIRECTORY : FILE_LINK_BROKEN;
    }
    if (S_ISDIR(info.st_mode)) return FILE_DIRECTORY;
    if (S_ISREG(info.st_mode)) return FILE_REGULAR;
    return FILE_OTHER;
}

std::string read_link(const std::string& path) {
    char target[PATH_MAX];
    ssize_t length = readlink(path.c_str(), target, sizeof(target));
    if (length < 0) return "(resolved)";
    return std::string(target, length);
}

bool read_file(const std::string& path, std::string* out) {
    int file = open(path.c_str(), O_RDONLY);
    if (file < 0) return false;
    out->clear();
    char buffer[4096];
    ssize_t count;
    while ((count = read(file, buffer, sizeof(buffer))) > 0) out->append(buffer, count);
    close(file);
    return count == 0;
}

String_List list_dir(const std::string& path) {
    String_List names;
    DIR* dir = opendir(path.c_str());
    if (!dir) return names;
    while (dirent* entry = readdir(dir)) {
        std::string name = entry->d_name;
        if (name == "." || name == "..") continue;
        size_t at = names.size();
        while (at > 0 && name < names[at - 1]) at--;
        names.insert(names.begin() + at, name);
    }
    closedir(dir);
    return names;
}

void open_folder(const std::string& path) {
#ifdef __APPLE__
    const char* program = "open";
#else
    const char* program = "xdg-open";
#endif
    signal(SIGCHLD, SIG_IGN); // nobody waits for it, so don't leave a zombie
    char* argv[] = {(char*)program, (char*)path.c_str(), nullptr};
    pid_t pid;
    posix_spawnp(&pid, program, nullptr, nullptr, argv, environ);
}

std::string to_lower(const std::string& s) { return to_lower_ascii(s); }

// ---------------------------------------------------------------------------- console

bool setup_console() { return isatty(STDOUT_FILENO); }

static bool write_to(int file, const std::string& text) {
    signal(SIGPIPE, SIG_IGN); // makes writing to a closed pipe fail instead of killing us
    size_t done = 0;
    while (done < text.size()) {
        ssize_t count = write(file, text.data() + done, text.size() - done);
        if (count < 0) {
            if (errno == EINTR) continue;
            return errno == EPIPE || errno == EBADF;
        }
        done += count;
    }
    return true;
}

bool write_stdout(const std::string& text) { return write_to(STDOUT_FILENO, text); }
bool write_stderr(const std::string& text) { return write_to(STDERR_FILENO, text); }
void show_error(const std::string& message) { write_stderr(message + "\n"); }

// ---------------------------------------------------------------------------- Windows PATH

bool is_admin() { return false; }
String_List read_user_path() { return {}; }
String_List read_system_path() { return {}; }
bool write_user_path(const String_List&) { return false; }
bool write_system_path(const String_List&) { return false; }
void broadcast_env_change() {}

} // namespace platform

#endif
