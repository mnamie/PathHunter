#ifdef _WIN32

#include "core/platform.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <winioctl.h>

#include <cstring>

namespace platform {

static const wchar_t* USER_ENV_KEY = L"Environment";
static const wchar_t* SYSTEM_ENV_KEY = L"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Environment";

// ---------------------------------------------------------------------------- UTF-8 <-> UTF-16

static std::wstring to_wide(const std::string& s) {
    if (s.empty()) return L"";
    int length = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring out(length, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &out[0], length);
    return out;
}

// Broken surrogate pairs become U+FFFD.
static std::string to_utf8(const std::wstring& s) {
    if (s.empty()) return "";
    int length = WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0, nullptr, nullptr);
    std::string out(length, '\0');
    WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), &out[0], length, nullptr, nullptr);
    return out;
}

static bool starts_with(const std::wstring& s, const wchar_t* prefix) {
    return s.compare(0, wcslen(prefix), prefix) == 0;
}

// ---------------------------------------------------------------------------- environment and files

static std::wstring full_path(const std::wstring& path) {
    DWORD size = GetFullPathNameW(path.c_str(), 0, nullptr, nullptr);
    if (size == 0) return path;
    std::wstring out(size, L'\0');
    DWORD length = GetFullPathNameW(path.c_str(), size, &out[0], nullptr);
    if (length == 0 || length >= size) return path;
    out.resize(length);
    return out;
}

// For the file functions, which only accept paths over MAX_PATH with a "\\?\" prefix.
static std::wstring file_path(const std::string& path) {
    std::wstring wide = to_wide(path);
    if (wide.size() < MAX_PATH - 12 || starts_with(wide, L"\\\\?\\")) return wide;
    wide = full_path(wide);
    if (starts_with(wide, L"\\\\?\\") || starts_with(wide, L"\\\\.\\")) return wide;
    if (starts_with(wide, L"\\\\")) return L"\\\\?\\UNC\\" + wide.substr(2);
    return L"\\\\?\\" + wide;
}

bool get_env(const std::string& name, std::string* value) {
    std::wstring wide_name = to_wide(name);
    std::wstring buffer(512, L'\0');
    while (true) {
        SetLastError(ERROR_SUCCESS);
        DWORD length = GetEnvironmentVariableW(wide_name.c_str(), &buffer[0], (DWORD)buffer.size());
        if (length == 0 && GetLastError() != ERROR_SUCCESS) return false;
        if (length < buffer.size()) {
            buffer.resize(length);
            *value = to_utf8(buffer);
            return true;
        }
        buffer.resize(length); // too small: `length` is the size it needs
    }
}

static HANDLE open_existing(const std::string& path, DWORD access, DWORD extra_flags) {
    DWORD share = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE;
    // Directories can only be opened with FILE_FLAG_BACKUP_SEMANTICS.
    DWORD flags = FILE_FLAG_BACKUP_SEMANTICS | extra_flags;
    return CreateFileW(file_path(path).c_str(), access, share, nullptr, OPEN_EXISTING, flags, nullptr);
}

File_Kind file_kind(const std::string& path) {
    DWORD attributes = GetFileAttributesW(file_path(path).c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES) return FILE_MISSING;
    if (!(attributes & FILE_ATTRIBUTE_REPARSE_POINT)) {
        if (attributes & FILE_ATTRIBUTE_DIRECTORY) return FILE_DIRECTORY;
        bool is_device = starts_with(full_path(to_wide(path)), L"\\\\.\\"); // NUL, CON...
        return is_device ? FILE_OTHER : FILE_REGULAR;
    }

    // GetFileAttributesW looks at the link itself. Opening it follows the link.
    HANDLE file = open_existing(path, 0, 0);
    if (file == INVALID_HANDLE_VALUE) return FILE_LINK_BROKEN;
    BY_HANDLE_FILE_INFORMATION info = {};
    bool ok = GetFileInformationByHandle(file, &info);
    CloseHandle(file);
    return ok && (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ? FILE_LINK_TO_DIRECTORY : FILE_LINK_BROKEN;
}

// The start of what FSCTL_GET_REPARSE_POINT returns for a link (REPARSE_DATA_BUFFER, which only the
// driver kit declares). The link's names come after it.
struct Reparse_Header {
    ULONG tag;
    USHORT data_length;
    USHORT reserved;
    USHORT target_offset; // in bytes, from the start of the names
    USHORT target_length;
    USHORT print_offset;
    USHORT print_length;
};

std::string read_link(const std::string& path) {
    const char* unreadable = "(resolved)";
    HANDLE file = open_existing(path, 0, FILE_FLAG_OPEN_REPARSE_POINT);
    if (file == INVALID_HANDLE_VALUE) return unreadable;
    std::vector<char> buffer(MAXIMUM_REPARSE_DATA_BUFFER_SIZE);
    DWORD size = 0;
    bool ok = DeviceIoControl(file, FSCTL_GET_REPARSE_POINT, nullptr, 0, buffer.data(), (DWORD)buffer.size(), &size,
                              nullptr);
    CloseHandle(file);

    Reparse_Header header;
    if (!ok || size < sizeof(header)) return unreadable;
    memcpy(&header, buffer.data(), sizeof(header));
    size_t names = sizeof(header);
    bool relative = false;
    if (header.tag == IO_REPARSE_TAG_SYMLINK) { // has flags before the names
        ULONG flags = 0;
        memcpy(&flags, buffer.data() + names, sizeof(flags));
        relative = flags & 1; // SYMLINK_FLAG_RELATIVE
        names += sizeof(flags);
    } else if (header.tag != IO_REPARSE_TAG_MOUNT_POINT) {
        return unreadable;
    }
    if (names + header.target_offset + header.target_length > size) return unreadable;

    std::wstring target(header.target_length / sizeof(wchar_t), L'\0');
    memcpy(&target[0], buffer.data() + names + header.target_offset, target.size() * sizeof(wchar_t));
    if (relative || !starts_with(target, L"\\??\\")) return to_utf8(target);

    // An absolute target is a kernel path: "\??\C:\dir" or "\??\UNC\server\share". Show the usual
    // form, unless the path only works with a "\\?\" prefix.
    std::wstring rest = target.substr(4);
    std::wstring plain;
    if (rest.size() >= 3 && rest[1] == L':' && rest[2] == L'\\') plain = rest;
    if (starts_with(rest, L"UNC\\")) plain = L"\\\\" + rest.substr(4);
    if (!plain.empty() && target.size() < MAX_PATH && full_path(plain) == plain) return to_utf8(plain);
    return to_utf8(L"\\\\?\\" + rest);
}

bool read_file(const std::string& path, std::string* out) {
    HANDLE file = open_existing(path, GENERIC_READ, 0);
    if (file == INVALID_HANDLE_VALUE) return false;
    out->clear();
    char buffer[4096];
    DWORD count = 0;
    bool ok = true;
    while (true) {
        ok = ReadFile(file, buffer, sizeof(buffer), &count, nullptr);
        if (!ok || count == 0) break;
        out->append(buffer, count);
    }
    CloseHandle(file);
    return ok;
}

String_List list_dir(const std::string&) { return {}; }

void open_folder(const std::string& path) {
    ShellExecuteW(nullptr, L"explore", to_wide(path).c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

std::string to_lower(const std::string& s) {
    std::wstring wide = to_wide(s);
    if (!wide.empty()) CharLowerBuffW(&wide[0], (DWORD)wide.size());
    return to_utf8(wide);
}

// ---------------------------------------------------------------------------- console

bool setup_console() {
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode = 0;
    if (!GetConsoleMode(out, &mode)) return false; // a file or a pipe
    SetConsoleMode(out, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
    return true;
}

static bool write_to(DWORD std_handle, const std::string& text) {
    HANDLE out = GetStdHandle(std_handle);
    DWORD mode = 0;
    if (GetConsoleMode(out, &mode)) {
        std::wstring wide = to_wide(text);
        size_t done = 0;
        while (done < wide.size()) {
            size_t left = wide.size() - done;
            DWORD count = 0;
            if (!WriteConsoleW(out, wide.data() + done, (DWORD)(left < 8192 ? left : 8192), &count, nullptr)) {
                return false;
            }
            done += count;
        }
        return true;
    }

    size_t done = 0;
    while (done < text.size()) {
        DWORD count = 0;
        if (!WriteFile(out, text.data() + done, (DWORD)(text.size() - done), &count, nullptr)) {
            DWORD error = GetLastError();
            // A closed pipe, or no console at all.
            return error == ERROR_BROKEN_PIPE || error == ERROR_NO_DATA || error == ERROR_INVALID_HANDLE;
        }
        done += count;
    }
    return true;
}

bool write_stdout(const std::string& text) { return write_to(STD_OUTPUT_HANDLE, text); }
bool write_stderr(const std::string& text) { return write_to(STD_ERROR_HANDLE, text); }

void show_error(const std::string& message) {
    MessageBoxW(nullptr, to_wide(message).c_str(), L"Path Hunter", MB_OK | MB_ICONERROR);
}

// ---------------------------------------------------------------------------- Windows PATH

bool is_admin() { return IsUserAnAdmin(); }

static String_List read_path_value(HKEY hive, const wchar_t* key_name) {
    HKEY key;
    if (RegOpenKeyExW(hive, key_name, 0, KEY_READ, &key) != ERROR_SUCCESS) return {};
    std::wstring value(2048, L'\0');
    DWORD size = 0; // in bytes
    LSTATUS status;
    while (true) {
        size = (DWORD)(value.size() * sizeof(wchar_t));
        status = RegQueryValueExW(key, L"Path", nullptr, nullptr, (BYTE*)&value[0], &size);
        if (status != ERROR_MORE_DATA) break;
        value.resize(value.size() * 2);
    }
    RegCloseKey(key);
    if (status != ERROR_SUCCESS) return {};

    value.resize(size / sizeof(wchar_t));
    while (!value.empty() && value.back() == L'\0') value.pop_back();

    String_List segments;
    for (const std::string& part : split(to_utf8(value), ';')) {
        std::string segment = trim(part);
        if (!segment.empty()) segments.push_back(segment);
    }
    return segments;
}

static bool write_path_value(HKEY hive, const wchar_t* key_name, const String_List& segments) {
    HKEY key;
    if (RegOpenKeyExW(hive, key_name, 0, KEY_READ | KEY_SET_VALUE, &key) != ERROR_SUCCESS) return false;
    std::wstring value = to_wide(join(segments, ";"));
    DWORD size = (DWORD)((value.size() + 1) * sizeof(wchar_t)); // with the NUL
    LSTATUS status = RegSetValueExW(key, L"Path", 0, REG_EXPAND_SZ, (const BYTE*)value.c_str(), size);
    RegCloseKey(key);
    return status == ERROR_SUCCESS;
}

String_List read_user_path() { return read_path_value(HKEY_CURRENT_USER, USER_ENV_KEY); }
String_List read_system_path() { return read_path_value(HKEY_LOCAL_MACHINE, SYSTEM_ENV_KEY); }

bool write_user_path(const String_List& segments) {
    return write_path_value(HKEY_CURRENT_USER, USER_ENV_KEY, segments);
}

bool write_system_path(const String_List& segments) {
    return write_path_value(HKEY_LOCAL_MACHINE, SYSTEM_ENV_KEY, segments);
}

void broadcast_env_change() {
    DWORD_PTR result = 0;
    SendMessageTimeoutW(HWND_BROADCAST, WM_SETTINGCHANGE, 0, (LPARAM)L"Environment", SMTO_ABORTIFHUNG, 5000, &result);
}

} // namespace platform

#endif
