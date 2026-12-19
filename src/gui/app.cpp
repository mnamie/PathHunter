#include "gui/app.h"

#include "core/expandvars.h"
#include "core/platform.h"
#include "gui/theme.h"

#include "imgui_stdlib.h"

namespace app {

using theme::px;

// ---------------------------------------------------------------------------- scanning

void rescan(App* app) {
    app->registry.user = platform::read_user_path();
    app->registry.system = platform::read_system_path();

    std::string path;
    if (app->view == VIEW_PROCESS) {
        platform::get_env("PATH", &path);
    } else {
        String_List segments;
        for (const std::string& segment : app->registry.system) segments.push_back(expandvars::windows(segment));
        for (const std::string& segment : app->registry.user) segments.push_back(expandvars::windows(segment));
        path = join(segments, ";");
    }

    app->entries.clear();
    if (!path.empty()) app->entries = audit::scan(source::load(), path);
    app->plan = cleanplan::build_plan(app->entries, app->registry.user, app->registry.system, platform::is_admin());
    app->selection = default_selection(app->plan);
}

void init(App* app) {
    rescan(app);
    app->clean_open = ON_WINDOWS && cleanplan::any_issue(app->plan);
}

// ---------------------------------------------------------------------------- entries

static Kind kind_of(audit::Entry_State state) {
    switch (state) {
    case audit::ENTRY_OK: return KIND_OK;
    case audit::ENTRY_SYMLINK: return KIND_SYMLINK;
    case audit::ENTRY_DUPLICATE: return KIND_DUPLICATE;
    case audit::ENTRY_EMPTY: return KIND_EMPTY;
    case audit::ENTRY_DEAD:
    case audit::ENTRY_FILE:
    case audit::ENTRY_DANGLING: break;
    }
    return KIND_DEAD;
}

static ImU32 kind_color(Kind kind) {
    switch (kind) {
    case KIND_OK: return theme::colors.ok;
    case KIND_SYMLINK: return theme::colors.symlink;
    case KIND_DUPLICATE: return theme::colors.duplicate;
    case KIND_EMPTY: return theme::colors.empty;
    case KIND_DEAD:
    case KIND_COUNT: break;
    }
    return theme::colors.dead;
}

// Both indexed by Kind.
static const char* KIND_LABELS[] = {"OK", "Dead", "Symlink", "Duplicate", "Empty"};
static const char* CARD_LABELS[] = {"Healthy", "Dead", "Symlinks", "Duplicates", "Empty"};

// Worded like the CLI's display::detail.
static std::string detail(const audit::Path_Entry& entry) {
    switch (entry.state) {
    case audit::ENTRY_OK: break;
    case audit::ENTRY_SYMLINK: return "links to " + entry.link_target;
    case audit::ENTRY_DUPLICATE: return str_fmt("duplicate #%d", entry.duplicate_index);
    case audit::ENTRY_DEAD: return "directory not found";
    case audit::ENTRY_DANGLING: return "dangling symlink";
    case audit::ENTRY_FILE: return "is a file, not a dir";
    case audit::ENTRY_EMPTY: return "means current directory — security risk";
    }
    return "";
}

static ImU32 source_color(const std::string& source) {
    if (source == "User") return theme::colors.accent;
    if (source == "System") return theme::colors.symlink;
    return theme::colors.muted;
}

// `needle` is the search text, in lowercase.
static bool is_visible(const App* app, const audit::Path_Entry& entry, const std::string& needle) {
    Kind kind = kind_of(entry.state);
    if (app->filter == FILTER_ISSUES && (kind == KIND_OK || kind == KIND_SYMLINK)) return false;
    if (app->filter == FILTER_KIND && kind != app->filter_kind) return false;
    return contains(platform::to_lower(entry.path), needle.c_str()) ||
           contains(platform::to_lower(entry.source), needle.c_str());
}

// ---------------------------------------------------------------------------- top and status bars

// Puts the next widgets, `width` pixels wide together, at the right end of the line.
static void align_right(float width) {
    ImGui::SameLine();
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - width);
}

static void top_bar(App* app) {
    float top = ImGui::GetCursorPosY();
    ImGui::SetCursorPosY(top + (ImGui::GetFrameHeight() - px(24)) / 2);
    theme::text("Path Hunter", theme::colors.accent, theme::bold, 24);
    ImGui::SameLine();
    ImGui::SetCursorPosY(top);
    ImGui::AlignTextToFramePadding();
    theme::text("v" PH_VERSION, theme::colors.muted);
    ImGui::SameLine(0, px(16));
#if defined(_WIN32)
    theme::badge("Windows", theme::colors.muted);
    ImGui::SameLine();
    if (app->plan.admin) {
        theme::badge("Administrator", theme::colors.duplicate);
    } else {
        theme::badge("Standard user", theme::colors.muted);
    }
#elif defined(__APPLE__)
    theme::badge("macOS", theme::colors.muted);
#else
    theme::badge("Unix", theme::colors.muted);
#endif

    int removals = removal_count(app);
    std::string clean_label = removals > 0 ? str_fmt("Clean up  (%d)###clean", removals) : "Clean up###clean";
    const char* theme_label = app->dark ? "Light mode" : "Dark mode";
    float spacing = ImGui::GetStyle().ItemSpacing.x;
    float width = theme::button_width("Rescan") + spacing + theme::button_width(theme_label);
    if (ON_WINDOWS) width += theme::button_width(clean_label.c_str()) + spacing;
    align_right(width);
    if (ON_WINDOWS) {
        ImGui::PushStyleColor(ImGuiCol_Text, app->clean_open ? theme::colors.accent : theme::colors.text);
        if (theme::toggle(clean_label.c_str(), app->clean_open)) app->clean_open = !app->clean_open;
        ImGui::PopStyleColor();
        ImGui::SameLine();
    }
    if (ImGui::Button("Rescan")) rescan(app);
    ImGui::SameLine();
    if (ImGui::Button(theme_label)) {
        app->dark = !app->dark;
        app->theme_changed = true;
    }
}

static void status_bar(App* app) {
    const char* what =
        app->view == VIEW_PROCESS ? "this process's PATH" : "registry PATH (as new programs see it)";
    theme::text(str_fmt("%d entries  ·  %s", (int)app->entries.size(), what), theme::colors.muted, theme::regular,
                theme::SMALL);
    if (!app->toast.empty() && ImGui::GetTime() < app->toast_until) {
        align_right(theme::text_size(app->toast, theme::bold).x);
        theme::text(app->toast, app->toast_ok ? theme::colors.ok : theme::colors.dead, theme::bold);
    }
}

// ---------------------------------------------------------------------------- summary cards

static void summary_cards(App* app) {
    float gap = ImGui::GetStyle().ItemSpacing.x;
    float width = (ImGui::GetContentRegionAvail().x - gap * (KIND_COUNT - 1)) / KIND_COUNT;
    ImVec2 padding = px(16, 12);
    float number_height = theme::text_size("0", theme::bold, 32).y;
    float height = padding.y * 2 + number_height + px(4) + ImGui::GetTextLineHeight();

    for (int i = 0; i < KIND_COUNT; i++) {
        Kind kind = (Kind)i;
        int count = 0;
        for (const audit::Path_Entry& entry : app->entries) {
            if (kind_of(entry.state) == kind) count++;
        }
        bool active = app->filter == FILTER_KIND && app->filter_kind == kind;
        ImU32 color = kind_color(kind);

        if (i > 0) ImGui::SameLine();
        ImVec2 pos = ImGui::GetCursorScreenPos();
        if (ImGui::InvisibleButton(CARD_LABELS[i], ImVec2(width, height))) {
            app->filter = active ? FILTER_ALL : FILTER_KIND;
            app->filter_kind = kind;
        }
        if (ImGui::IsItemHovered()) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);

        ImDrawList* draw = ImGui::GetWindowDrawList();
        ImVec2 end = ImVec2(pos.x + width, pos.y + height);
        draw->AddRectFilled(pos, end, theme::colors.card, px(12));
        draw->AddRect(pos, end, active ? color : theme::colors.border, px(12), px(active ? 1.5f : 1));
        ImVec2 at = ImVec2(pos.x + padding.x, pos.y + padding.y);
        ImGui::PushFont(theme::bold, 32);
        draw->AddText(at, count == 0 ? theme::colors.muted : color, str_fmt("%d", count).c_str());
        ImGui::PopFont();
        at.y += number_height + px(4);
        draw->AddCircleFilled(ImVec2(at.x + px(4), at.y + ImGui::GetTextLineHeight() / 2), px(4), color);
        draw->AddText(ImVec2(at.x + px(16), at.y), theme::colors.muted, CARD_LABELS[i]);
    }
}

// ---------------------------------------------------------------------------- toolbar

static void toolbar(App* app) {
    ImGui::SetNextItemWidth(px(280));
    ImGui::InputTextWithHint("##search", "Filter by path or source…", &app->search);
    ImGui::SameLine(0, px(16));
    if (theme::toggle("All", app->filter == FILTER_ALL)) app->filter = FILTER_ALL;
    ImGui::SameLine();
    if (theme::toggle("Issues only", app->filter == FILTER_ISSUES)) app->filter = FILTER_ISSUES;
    if (!ON_WINDOWS) return;

    float spacing = ImGui::GetStyle().ItemSpacing.x;
    align_right(theme::text_size("View").x + spacing + theme::button_width("This process") + spacing +
                theme::button_width("Registry"));
    View view = app->view;
    ImGui::AlignTextToFramePadding();
    theme::text("View", theme::colors.muted);
    ImGui::SameLine();
    if (theme::toggle("This process", view == VIEW_PROCESS)) view = VIEW_PROCESS;
    if (ImGui::IsItemHovered()) theme::tooltip("The PATH this app inherited when it started");
    ImGui::SameLine();
    if (theme::toggle("Registry", view == VIEW_REGISTRY)) view = VIEW_REGISTRY;
    if (ImGui::IsItemHovered()) {
        theme::tooltip("System + User PATH from the registry — what newly launched programs get");
    }
    if (view != app->view) {
        app->view = view;
        rescan(app);
    }
}

// ---------------------------------------------------------------------------- entry table

static const float ROW_HEIGHT = 32;

// Draws text in the middle of the current cell's row, cut to the cell. Doesn't move the cursor.
static void cell_text(const std::string& s, ImU32 color, ImFont* font, float size) {
    ImGui::PushFont(font, size);
    ImVec2 pos = ImGui::GetCursorScreenPos();
    pos.y += (px(ROW_HEIGHT) - ImGui::GetTextLineHeight()) / 2;
    std::string shown = theme::fit(s, ImGui::GetContentRegionAvail().x);
    ImGui::GetWindowDrawList()->AddText(pos, color, shown.c_str());
    ImGui::PopFont();
}

static void entry_row(int index, const audit::Path_Entry& entry) {
    Kind kind = kind_of(entry.state);
    ImU32 color = kind_color(kind);
    std::string details = detail(entry);

    ImGui::TableNextRow(0, px(ROW_HEIGHT));
    ImGui::PushID(index);
    ImGui::TableNextColumn();
    ImVec2 pos = ImGui::GetCursorScreenPos();
    // Covers the whole row, for the hover color and the menu.
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0)); // it would grow into the other rows
    ImGui::Selectable("##row", false, ImGuiSelectableFlags_SpanAllColumns, ImVec2(0, px(ROW_HEIGHT)));
    ImGui::PopStyleVar();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort)) {
        int column = ImGui::TableGetHoveredColumn();
        if (column == 2) theme::tooltip(entry.path);
        if (column == 4 && !details.empty()) theme::tooltip(details);
    }
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, px(6, 6));
    if (ImGui::BeginPopupContextItem("menu")) {
        if (ImGui::MenuItem("Copy path")) ImGui::SetClipboardText(entry.path.c_str());
        bool is_directory = kind == KIND_OK || kind == KIND_SYMLINK;
        if (ImGui::MenuItem("Open folder", nullptr, false, is_directory)) platform::open_folder(entry.path);
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar();
    ImGui::SetCursorScreenPos(pos);
    cell_text(str_fmt("%d", index + 1), theme::colors.muted, theme::regular, theme::SMALL);

    ImGui::TableNextColumn();
    pos = ImGui::GetCursorScreenPos();
    float pill_height = theme::text_size("X", theme::bold, theme::SMALL).y + px(3) * 2;
    theme::draw_pill(ImVec2(pos.x, pos.y + (px(ROW_HEIGHT) - pill_height) / 2), KIND_LABELS[kind], color);

    ImGui::TableNextColumn();
    bool is_bad = kind == KIND_DEAD || kind == KIND_EMPTY;
    cell_text(entry.path, is_bad ? color : theme::colors.text, theme::mono, 16);

    ImGui::TableNextColumn();
    if (!entry.source.empty()) {
        pos = ImGui::GetCursorScreenPos();
        pos.y += (px(ROW_HEIGHT) - theme::badge_height()) / 2;
        theme::draw_badge(pos, entry.source, source_color(entry.source), ImGui::GetContentRegionAvail().x);
    }

    ImGui::TableNextColumn();
    cell_text(details, color, theme::regular, theme::BODY);
    ImGui::PopID();
}

static void entry_table(App* app) {
    std::vector<int> rows;
    std::string needle = platform::to_lower(app->search);
    for (size_t i = 0; i < app->entries.size(); i++) {
        if (is_visible(app, app->entries[i], needle)) rows.push_back((int)i);
    }
    if (rows.empty()) {
        const char* message =
            app->entries.empty() ? "PATH is not set or empty." : "No entries match the current filter.";
        float width = theme::text_size(message, theme::regular, 20).x;
        ImGui::Dummy(px(0, 40));
        ImGui::SetCursorPosX((ImGui::GetWindowWidth() - width) / 2);
        theme::text(message, theme::colors.muted, theme::regular, 20);
        return;
    }

    ImGui::PushStyleColor(ImGuiCol_ChildBg, theme::colors.card);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, px(8, 6));
    ImGui::BeginChild("table", ImVec2(0, 0), ImGuiChildFlags_Borders);
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();

    ImGuiTableFlags flags = ImGuiTableFlags_RowBg | ImGuiTableFlags_Resizable | ImGuiTableFlags_ScrollY |
                            ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_NoBordersInBodyUntilResize;
    if (ImGui::BeginTable("entries", 5, flags)) {
        ImGuiTableColumnFlags fixed = ImGuiTableColumnFlags_WidthFixed;
        ImGui::TableSetupColumn("#", fixed | ImGuiTableColumnFlags_NoResize, px(28));
        ImGui::TableSetupColumn("Status", fixed | ImGuiTableColumnFlags_NoResize, px(110));
        ImGui::TableSetupColumn("Path", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("Source", fixed, px(110));
        ImGui::TableSetupColumn("Details", fixed, px(180));
        ImGui::TableSetupScrollFreeze(0, 1); // the headers stay while scrolling

        ImGui::PushFont(theme::bold, theme::SMALL);
        ImGui::PushStyleColor(ImGuiCol_Text, theme::colors.muted);
        ImGui::TableNextRow(ImGuiTableRowFlags_Headers, px(28));
        for (int i = 0; i < 5; i++) {
            ImGui::TableSetColumnIndex(i);
            ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (px(28) - ImGui::GetTextLineHeight()) / 2);
            ImGui::TextUnformatted(ImGui::TableGetColumnName(i));
        }
        ImGui::PopStyleColor();
        ImGui::PopFont();

        for (int index : rows) entry_row(index, app->entries[index]);
        ImGui::EndTable();
    }
    ImGui::EndChild();
}

// ---------------------------------------------------------------------------- the window

// A part of the window that fills its width, with its own background and padding.
static void begin_bar(const char* name, float height, ImU32 color, ImVec2 padding) {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, color);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, padding);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 0);
    ImGui::BeginChild(name, ImVec2(0, height), ImGuiChildFlags_AlwaysUseWindowPadding,
                      ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor();
}

void frame(App* app) {
    ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(io.DisplaySize);
    ImGui::Begin("main", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                     ImGuiWindowFlags_NoBringToFrontOnFocus);

    float top_height = ImGui::GetFrameHeight() + px(12) * 2;
    float status_height = ImGui::GetTextLineHeight() + px(8) * 2;
    float body_height = io.DisplaySize.y - top_height - status_height;
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0)); // no gaps between the bars
    begin_bar("top", top_height, theme::colors.panel, px(20, 12));
    ImGui::PopStyleVar();
    top_bar(app);
    ImGui::EndChild();

    ImGui::SetCursorPosY(top_height);
    begin_bar("body", body_height, theme::colors.bg, px(20, 20));
    summary_cards(app);
    ImGui::Dummy(px(0, 2));
    toolbar(app);
    entry_table(app);
    ImGui::EndChild();

    ImGui::SetCursorPosY(top_height + body_height);
    begin_bar("status", status_height, theme::colors.panel, px(20, 8));
    status_bar(app);
    ImGui::EndChild();

    ImDrawList* draw = ImGui::GetWindowDrawList();
    float status_top = top_height + body_height;
    draw->AddLine(ImVec2(0, top_height), ImVec2(io.DisplaySize.x, top_height), theme::colors.border, px(1));
    draw->AddLine(ImVec2(0, status_top), ImVec2(io.DisplaySize.x, status_top), theme::colors.border, px(1));
    ImGui::End();

    if (app->clean_open) clean_panel(app, ImVec2(0, top_height), ImVec2(io.DisplaySize.x, status_top));
}

} // namespace app
