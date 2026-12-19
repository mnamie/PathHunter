// How the GUI looks: colors, fonts, spacing, and the small widgets every view uses.
#pragma once

#include "core/common.h"

#include "imgui.h"

namespace theme {

struct Palette {
    ImU32 bg, panel, card, border;
    ImU32 text, muted, accent;
    ImU32 ok, symlink, duplicate, dead, empty; // one for each kind of entry
};

// The current colors.
extern Palette colors;
extern ImFont* regular;
extern ImFont* bold;
extern ImFont* mono;

const float BODY = 17;
const float SMALL = 14;

// Once, after creating the ImGui context.
void load_fonts();
// Sets `colors` and ImGui's style. `scale` is the monitor's (1.5 for 150%).
void apply(bool dark, float scale);

// Sizes are written for a scale of 1. These turn them into pixels.
float px(float size);
ImVec2 px(float x, float y);
// `color` with its opacity multiplied by `alpha`.
ImU32 fade(ImU32 color, float alpha);

// ---------------------------------------------------------------------------- widgets

void text(const std::string& s, ImU32 color, ImFont* font = regular, float size = BODY);
void text_wrapped(const std::string& s, ImU32 color, ImFont* font = regular, float size = BODY);
ImVec2 text_size(const std::string& s, ImFont* font = regular, float size = BODY);
// `s`, cut with a "…" if it's wider than `width` pixels in the current font.
std::string fit(const std::string& s, float width);
// How wide a button with this label is.
float button_width(const char* label);
// A label to click, highlighted while `active`.
bool toggle(const char* label, bool active);
// The last widget's tooltip.
void tooltip(const std::string& s);

// These two draw at a position, and return their width.
// A rounded, tinted label with a dot: the status of an entry.
float draw_pill(ImVec2 pos, const char* label, ImU32 color);
// A label in an outline. Cut to `max_width`.
float draw_badge(ImVec2 pos, const std::string& label, ImU32 color, float max_width);
float badge_height();
// The badge as a widget.
void badge(const char* label, ImU32 color);

} // namespace theme
