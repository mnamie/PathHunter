#include "cli/display.h"

namespace display {

#define RESET "\x1b[0m"
#define BOLD "\x1b[1m"
#define DIM "\x1b[2m"
#define RED "\x1b[31m"
#define GREEN "\x1b[32m"
#define YELLOW "\x1b[33m"
#define MAGENTA "\x1b[35m"
#define CYAN "\x1b[36m"

static const int DIVIDER_WIDTH = 68;
static const int MAX_PATH_WIDTH = 50;
static const int MAX_SOURCE_WIDTH = 22;

// How each state looks. An empty color leaves the text alone.
struct State_Style {
    const char* icon;
    const char* icon_color;
    const char* path_color;
    const char* detail_color;
};

static State_Style style_of(audit::Entry_State state) {
    switch (state) {
    case audit::ENTRY_OK: return {"✓", GREEN BOLD, "", DIM};
    case audit::ENTRY_SYMLINK: return {"~", CYAN BOLD, "", CYAN};
    case audit::ENTRY_DUPLICATE: return {"⚠", YELLOW BOLD, YELLOW, YELLOW};
    case audit::ENTRY_EMPTY: return {"!", MAGENTA BOLD, MAGENTA, MAGENTA DIM};
    case audit::ENTRY_DEAD:
    case audit::ENTRY_FILE:
    case audit::ENTRY_DANGLING: break;
    }
    return {"✗", RED BOLD, RED BOLD, RED DIM};
}

static std::string paint(const char* color, const std::string& text, bool no_color) {
    if (no_color || !color[0]) return text;
    return color + text + RESET;
}

std::string truncate(const std::string& s, int max) {
    if (utf8_length(s) <= max) return s;
    return utf8_prefix(s, max > 0 ? max - 1 : 0) + "…";
}

std::string pad_right(const std::string& s, int width) {
    int missing = width - utf8_length(s);
    return missing > 0 ? s + std::string(missing, ' ') : s;
}

std::string detail(const audit::Path_Entry& entry) {
    switch (entry.state) {
    case audit::ENTRY_DUPLICATE: return str_fmt("  [duplicate #%d]", entry.duplicate_index);
    case audit::ENTRY_SYMLINK: return "  [→ " + entry.link_target + "]";
    case audit::ENTRY_DANGLING: return "  [dangling symlink]";
    case audit::ENTRY_FILE: return "  [is a file, not a dir]";
    case audit::ENTRY_EMPTY: return "  [means current directory — security risk]";
    case audit::ENTRY_OK:
    case audit::ENTRY_DEAD: break;
    }
    return "";
}

static std::string divider(bool no_color) {
    std::string line = "  ";
    for (int i = 0; i < DIVIDER_WIDTH; i++) line += "─";
    return paint(CYAN, line, no_color) + "\n";
}

static std::string render_entry(const audit::Path_Entry& entry, int path_width, int source_width, bool no_color) {
    State_Style style = style_of(entry.state);
    std::string path = pad_right(truncate(entry.path, path_width), path_width);
    std::string source = pad_right(entry.source, source_width);
    return paint(style.icon_color, str_fmt("  %s  ", style.icon), no_color) +
           paint(style.path_color, path, no_color) +
           paint(CYAN DIM, "  " + source, no_color) +
           paint(style.detail_color, detail(entry), no_color) + "\n";
}

static std::string render_summary(const std::vector<audit::Path_Entry>& entries, bool no_color) {
    int ok = 0, dead = 0, symlinks = 0, duplicates = 0, empty = 0;
    for (const audit::Path_Entry& entry : entries) {
        if (entry.state == audit::ENTRY_OK) ok++;
        if (entry.state == audit::ENTRY_SYMLINK) symlinks++;
        if (entry.state == audit::ENTRY_DUPLICATE) duplicates++;
        if (entry.state == audit::ENTRY_EMPTY) empty++;
        if (audit::is_dead(entry.state)) dead++;
    }

    // In color, a PATH without dead entries gets an all-green line that doesn't mention them.
    bool all_green = !no_color && dead == 0;
    String_List parts;
    if (ok > 0) parts.push_back(str_fmt("%d ok", ok));
    if (!all_green) parts.push_back(paint(RED BOLD, str_fmt("%d dead", dead), no_color));
    if (symlinks > 0) parts.push_back(str_fmt("%d symlinks", symlinks));
    if (duplicates > 0) parts.push_back(str_fmt("%d duplicates", duplicates));
    if (empty > 0) parts.push_back(str_fmt("%d empty", empty));

    const char* separator = "  ·  ";
    std::string line = all_green ? paint(GREEN BOLD, join(parts, separator), no_color)
                                 : join(parts, paint(DIM, separator, no_color).c_str());
    return "  Summary   " + line + (no_color ? "\n" : "\n\n");
}

std::string render(const std::vector<audit::Path_Entry>& entries, bool no_color, bool only_dead) {
    int path_width = 0, source_width = 0;
    for (const audit::Path_Entry& entry : entries) {
        int path_length = utf8_length(entry.path);
        int source_length = utf8_length(entry.source);
        if (path_length > path_width) path_width = path_length;
        if (source_length > source_width) source_width = source_length;
    }
    if (path_width > MAX_PATH_WIDTH) path_width = MAX_PATH_WIDTH;
    if (source_width > MAX_SOURCE_WIDTH) source_width = MAX_SOURCE_WIDTH;

    std::string out = paint(CYAN BOLD, "  Path Hunter", no_color) + "  " PH_VERSION "\n";
    out += "  Scanning " + paint(BOLD, "$PATH", no_color) + str_fmt(" — %d entries", (int)entries.size());
    out += only_dead ? "  (showing dead only)\n" : "\n";
    out += divider(no_color);
    for (const audit::Path_Entry& entry : entries) {
        // "Only dead" still shows empty entries: they are a problem too.
        if (only_dead && !audit::is_dead(entry.state) && entry.state != audit::ENTRY_EMPTY) continue;
        out += render_entry(entry, path_width, source_width, no_color);
    }
    out += divider(no_color);
    out += render_summary(entries, no_color);
    return out;
}

} // namespace display
