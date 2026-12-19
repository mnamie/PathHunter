// The "Clean up" panel and its confirmation.

#include "core/platform.h"
#include "gui/app.h"
#include "gui/theme.h"

namespace app {

using theme::px;

static const char* CONFIRM = "Apply changes?";

// ---------------------------------------------------------------------------- the selection

static String_List duplicate_keys(const std::vector<cleanplan::Duplicate>& duplicates) {
    String_List keys;
    for (const cleanplan::Duplicate& duplicate : duplicates) keys.push_back(duplicate.key);
    return keys;
}

cleanplan::Selection default_selection(const cleanplan::Plan& plan) {
    cleanplan::Selection selection;
    selection.user_dead = cleanplan::entry_keys(plan.user_dead);
    selection.user_redundant = cleanplan::segment_keys(plan.user_redundant);
    selection.user_duplicates = duplicate_keys(plan.user_duplicates);
    if (plan.admin) {
        selection.system_dead = cleanplan::entry_keys(plan.system_dead);
        selection.system_duplicates = duplicate_keys(plan.system_duplicates);
    }
    return selection;
}

cleanplan::Registry_Paths preview(const App* app) {
    return cleanplan::apply(app->registry, app->plan.admin, app->selection);
}

// What the selection removes from each value.
static cleanplan::Registry_Paths removals(const App* app) {
    cleanplan::Registry_Paths after = preview(app);
    return {cleanplan::removed(app->registry.user, after.user), cleanplan::removed(app->registry.system, after.system)};
}

int removal_count(const App* app) {
    cleanplan::Registry_Paths gone = removals(app);
    return (int)(gone.user.size() + gone.system.size());
}

static void set_selected(String_List* selected, const std::string& key, bool on) {
    for (size_t i = 0; i < selected->size(); i++) {
        if ((*selected)[i] != key) continue;
        if (!on) selected->erase(selected->begin() + i);
        return;
    }
    if (on) selected->push_back(key);
}

// Writes the selection to the registry.
static void apply_selection(App* app) {
    cleanplan::Registry_Paths after = preview(app);
    bool ok = true;
    bool changed = false;
    if (after.user != app->registry.user) {
        ok = platform::write_user_path(after.user) && ok;
        changed = true;
    }
    if (app->plan.admin && after.system != app->registry.system) {
        ok = platform::write_system_path(after.system) && ok;
        changed = true;
    }
    if (changed) platform::broadcast_env_change();

    // Our own PATH is out of date now, so show what new programs get.
    app->view = VIEW_REGISTRY;
    rescan(app);
    app->toast = ok ? "PATH updated. Restart your shell for changes to take effect."
                    : "Failed to write the registry PATH.";
    app->toast_ok = ok;
    app->toast_until = ImGui::GetTime() + 6;
}

// ---------------------------------------------------------------------------- the panel

struct Item {
    std::string key;
    std::string label;
};

static std::vector<Item> entry_items(const std::vector<audit::Path_Entry>& entries) {
    std::vector<Item> items;
    for (const audit::Path_Entry& entry : entries) items.push_back({cleanplan::entry_key(entry), entry.path});
    return items;
}

static std::vector<Item> segment_items(const String_List& segments) {
    std::vector<Item> items;
    for (const std::string& segment : segments) items.push_back({cleanplan::segment_key(segment), segment});
    return items;
}

static std::vector<Item> duplicate_items(const std::vector<cleanplan::Duplicate>& duplicates) {
    std::vector<Item> items;
    for (const cleanplan::Duplicate& duplicate : duplicates) {
        items.push_back({duplicate.key, duplicate.display + str_fmt("  ×%d", duplicate.extra + 1)});
    }
    return items;
}

static bool small_checkbox(const char* id, bool* on) {
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, px(3, 3));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, px(4));
    ImGui::PushStyleColor(ImGuiCol_FrameBg, theme::colors.bg);
    ImGui::PushStyleColor(ImGuiCol_Border, theme::fade(theme::colors.muted, 0.6f));
    bool changed = ImGui::Checkbox(id, on);
    ImGui::PopStyleColor(2);
    ImGui::PopStyleVar(2);
    return changed;
}

static void begin_group(const char* title) {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, theme::colors.card);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, px(12, 12));
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, px(10));
    ImGui::BeginChild(title, ImVec2(0, 0), ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY);
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor();
    theme::text(title, theme::colors.text, theme::bold);
}

// A checkbox for each item, and one in the title for all of them. Without admin rights the System
// groups can be read but not used.
static void group(const char* title, bool enabled, const std::vector<Item>& items, String_List* selected) {
    if (items.empty()) return;
    begin_group(title);

    bool all = true;
    for (const Item& item : items) all = all && contains(*selected, item.key);
    float box = ImGui::GetTextLineHeight() + px(3) * 2;
    ImGui::BeginDisabled(!enabled);
    ImGui::SameLine(ImGui::GetWindowWidth() - px(12) - box);
    if (small_checkbox("##all", &all)) {
        for (const Item& item : items) set_selected(selected, item.key, all);
    }
    ImGui::EndDisabled();
    if (ImGui::IsItemHovered()) theme::tooltip("Select all");

    if (!enabled) {
        theme::text_wrapped("Requires administrator — will be skipped", theme::colors.duplicate, theme::regular,
                            theme::SMALL);
    }
    ImGui::BeginDisabled(!enabled);
    for (size_t i = 0; i < items.size(); i++) {
        ImGui::PushID((int)i);
        bool on = contains(*selected, items[i].key);
        bool changed = small_checkbox("##item", &on);
        ImGui::SameLine();
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + px(3)); // level with the box
        theme::text_wrapped(items[i].label, theme::colors.text, theme::mono, 15);
        if (ImGui::IsItemClicked()) {
            on = !on;
            changed = true;
        }
        if (changed) set_selected(selected, items[i].key, on);
        ImGui::PopID();
    }
    ImGui::EndDisabled();
    ImGui::EndChild();
}

static void shell_group(const std::vector<audit::Path_Entry>& entries) {
    if (entries.empty()) return;
    begin_group("Dead · Shell-injected");
    theme::text_wrapped("Not in the registry (added by a shell or launcher) — can't be cleaned here.",
                        theme::colors.muted, theme::regular, theme::SMALL);
    for (const audit::Path_Entry& entry : entries) {
        ImVec2 pos = ImGui::GetCursorScreenPos();
        ImVec2 center = ImVec2(pos.x + px(4), pos.y + ImGui::GetTextLineHeight() / 2);
        ImGui::GetWindowDrawList()->AddCircleFilled(center, px(4), theme::colors.dead);
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + px(16));
        theme::text_wrapped(entry.path, theme::colors.muted, theme::mono, 15);
    }
    ImGui::EndChild();
}

static void centered_text(const char* s, ImU32 color, float size) {
    ImGui::SetCursorPosX((ImGui::GetWindowWidth() - theme::text_size(s, theme::regular, size).x) / 2);
    theme::text(s, color, theme::regular, size);
}

// A button filled with `color`.
static bool filled_button(const char* label, ImU32 color, ImVec2 size) {
    ImGui::PushFont(theme::bold, theme::BODY);
    ImGui::PushStyleColor(ImGuiCol_Text, theme::colors.bg);
    ImGui::PushStyleColor(ImGuiCol_Button, color);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, theme::fade(color, 0.85f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, theme::fade(color, 0.7f));
    bool clicked = ImGui::Button(label, size);
    ImGui::PopStyleColor(4);
    ImGui::PopFont();
    return clicked;
}

static void removal_list(const char* title, const String_List& segments) {
    if (segments.empty()) return;
    theme::text(title, theme::colors.text, theme::bold);
    for (const std::string& segment : segments) {
        theme::text("−", theme::colors.dead, theme::bold);
        ImGui::SameLine();
        theme::text_wrapped(segment, theme::colors.text, theme::mono, 15);
    }
}

static void confirm_popup(App* app) {
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(px(564), 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, px(22, 22));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, px(14));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, px(1));
    bool open = ImGui::BeginPopupModal(CONFIRM, nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove);
    ImGui::PopStyleVar(3);
    if (!open) return;

    theme::text(CONFIRM, theme::colors.text, theme::bold, 24);
    theme::text("These segments will be removed from the registry PATH:", theme::colors.muted);
    ImGui::Dummy(px(0, 2));

    cleanplan::Registry_Paths gone = removals(app);
    ImGui::SetNextWindowSizeConstraints(ImVec2(0, 0), ImVec2(px(10000), px(320)));
    ImGui::BeginChild("list", ImVec2(0, 0), ImGuiChildFlags_AutoResizeY);
    removal_list("User PATH", gone.user);
    removal_list("System PATH", gone.system);
    ImGui::EndChild();

    ImGui::PushStyleColor(ImGuiCol_ChildBg, theme::fade(theme::colors.duplicate, 0.16f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, px(10, 6));
    ImGui::BeginChild("note", ImVec2(0, 0), ImGuiChildFlags_AlwaysUseWindowPadding | ImGuiChildFlags_AutoResizeY);
    theme::text("Running shells keep their old PATH until restarted.", theme::colors.duplicate, theme::regular,
                theme::SMALL);
    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
    ImGui::Dummy(px(0, 4));

    if (filled_button("Apply", theme::colors.dead, ImVec2(0, 0))) {
        apply_selection(app);
        ImGui::CloseCurrentPopup();
    }
    ImGui::SameLine();
    // Pressing a button in here makes it the active item, which would otherwise count as not hovering.
    ImGuiHoveredFlags inside = ImGuiHoveredFlags_ChildWindows | ImGuiHoveredFlags_AllowWhenBlockedByActiveItem;
    bool clicked_outside = ImGui::IsMouseClicked(0) && !ImGui::IsWindowHovered(inside);
    if (ImGui::Button("Cancel") || ImGui::IsKeyPressed(ImGuiKey_Escape) || clicked_outside) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

void clean_panel(App* app, ImVec2 top_left, ImVec2 bottom_right) {
    float width = px(400);
    if (width > bottom_right.x - top_left.x) width = bottom_right.x - top_left.x;
    ImGui::SetNextWindowPos(ImVec2(bottom_right.x - width, top_left.y));
    ImGui::SetNextWindowSize(ImVec2(width, bottom_right.y - top_left.y));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, theme::colors.panel);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, px(16, 16));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, px(1));
    ImGui::Begin("clean", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                     ImGuiWindowFlags_NoFocusOnAppearing);
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor();

    theme::text("Clean up", theme::colors.text, theme::bold, 24);
    theme::text_wrapped("Remove dead and redundant entries from the registry PATH.", theme::colors.muted);
    ImGui::Dummy(px(0, 4));

    const cleanplan::Plan& plan = app->plan;
    if (!cleanplan::any_issue(plan)) {
        ImGui::Dummy(px(0, 20));
        centered_text("Nothing to clean.", theme::colors.ok, 20);
        centered_text("Your PATH looks tidy.", theme::colors.muted, theme::BODY);
        ImGui::End();
        return;
    }

    float button_height = px(36);
    ImGui::BeginChild("groups", ImVec2(0, -(button_height + px(10))));
    cleanplan::Selection* selection = &app->selection;
    group("Dead · User", true, entry_items(plan.user_dead), &selection->user_dead);
    group("Dead · System", plan.admin, entry_items(plan.system_dead), &selection->system_dead);
    group("Redundant · User entries already in System", true, segment_items(plan.user_redundant),
          &selection->user_redundant);
    group("Duplicates within User", true, duplicate_items(plan.user_duplicates), &selection->user_duplicates);
    group("Duplicates within System", plan.admin, duplicate_items(plan.system_duplicates),
          &selection->system_duplicates);
    shell_group(plan.shell_dead);
    ImGui::EndChild();

    int count = removal_count(app);
    std::string label = str_fmt("Remove %d %s###remove", count, cleanplan::entry_noun(count));
    ImGui::SetCursorPosY(ImGui::GetWindowHeight() - px(16) - button_height);
    if (count > 0) {
        if (filled_button(label.c_str(), theme::colors.accent, ImVec2(-1, button_height))) ImGui::OpenPopup(CONFIRM);
    } else {
        ImGui::BeginDisabled();
        ImGui::Button(label.c_str(), ImVec2(-1, button_height));
        ImGui::EndDisabled();
    }
    confirm_popup(app);
    ImGui::End();
}

} // namespace app
