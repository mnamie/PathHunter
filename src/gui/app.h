// The GUI's state and views: the audit table (app.cpp), and the clean-up panel with its
// confirmation (clean_view.cpp).
#pragma once

#include "core/cleanplan.h"

#include "imgui.h"

namespace app {

// Entry states as the summary cards group them.
enum Kind {
    KIND_OK,
    KIND_DEAD,
    KIND_SYMLINK,
    KIND_DUPLICATE,
    KIND_EMPTY,
    KIND_COUNT,
};

// Which PATH the table shows.
enum View {
    VIEW_PROCESS,  // the one this program inherited, which is what `ph` audits
    VIEW_REGISTRY, // System + User from the registry, expanded: what new programs get
};

enum Filter {
    FILTER_ALL,
    FILTER_ISSUES,
    FILTER_KIND, // only `App::filter_kind`
};

struct App {
    // The last scan.
    View view = VIEW_PROCESS;
    std::vector<audit::Path_Entry> entries;
    cleanplan::Registry_Paths registry;
    cleanplan::Plan plan;

    // The table.
    Filter filter = FILTER_ALL;
    Kind filter_kind = KIND_OK;
    std::string search;

    // Cleaning.
    cleanplan::Selection selection;
    bool clean_open = false;

    // The message in the status bar, until a time in ImGui::GetTime().
    std::string toast;
    bool toast_ok = true;
    double toast_until = 0;

    bool dark = true;
    bool theme_changed = false; // main.cpp then applies the theme, between two frames
};

void init(App* app);
void rescan(App* app);
// Draws everything.
void frame(App* app);

// ---------------------------------------------------------------------------- clean_view.cpp

// Everything that can be removed.
cleanplan::Selection default_selection(const cleanplan::Plan& plan);
// The registry values as the selection would leave them.
cleanplan::Registry_Paths preview(const App* app);
// How many segments the selection removes.
int removal_count(const App* app);
// Floats over the right side of the area from `top_left` to `bottom_right`.
void clean_panel(App* app, ImVec2 top_left, ImVec2 bottom_right);

} // namespace app
