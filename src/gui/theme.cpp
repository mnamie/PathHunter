#include "gui/theme.h"

#include "core/platform.h"

namespace theme {

Palette colors;
ImFont* regular;
ImFont* bold;
ImFont* mono;

static float current_scale = 1;

static constexpr ImU32 rgb(unsigned hex) {
    return IM_COL32((hex >> 16) & 0xFF, (hex >> 8) & 0xFF, hex & 0xFF, 0xFF);
}

static const Palette DARK = {
    rgb(0x0f1115), rgb(0x15181d), rgb(0x1b1f26), rgb(0x2a2f38),
    rgb(0xe6e8eb), rgb(0x8b93a1), rgb(0x22d3ee),
    rgb(0x34d399), rgb(0x38bdf8), rgb(0xfbbf24), rgb(0xf87171), rgb(0xe879f9),
};

static const Palette LIGHT = {
    rgb(0xf6f7f9), rgb(0xeef0f3), rgb(0xffffff), rgb(0xdde1e6),
    rgb(0x1a1d21), rgb(0x6b7280), rgb(0x0891b2),
    rgb(0x059669), rgb(0x0284c7), rgb(0xb45309), rgb(0xdc2626), rgb(0xc026d3),
};

// The first of these files that exists, or ImGui's own font.
static ImFont* load_font(const String_List& paths) {
    for (const std::string& path : paths) {
        if (platform::file_kind(path) == platform::FILE_MISSING) continue;
        ImFont* font = ImGui::GetIO().Fonts->AddFontFromFileTTF(path.c_str());
        if (font) return font;
    }
    return ImGui::GetIO().Fonts->AddFontDefaultVector();
}

void load_fonts() {
    std::string windir = "C:\\Windows";
    platform::get_env("WINDIR", &windir);
    std::string win = windir + "\\Fonts\\";
    std::string dejavu = "/usr/share/fonts/truetype/dejavu/"; // Debian, Ubuntu
    std::string dejavu_arch = "/usr/share/fonts/TTF/";
    std::string mac = "/System/Library/Fonts/";

    regular = load_font({win + "segoeui.ttf", mac + "SFNS.ttf", dejavu + "DejaVuSans.ttf", dejavu_arch + "DejaVuSans.ttf"});
    bold = load_font({win + "seguisb.ttf", mac + "Supplemental/Arial Bold.ttf", dejavu + "DejaVuSans-Bold.ttf",
                      dejavu_arch + "DejaVuSans-Bold.ttf"});
    mono = load_font({win + "consola.ttf", mac + "Menlo.ttc", dejavu + "DejaVuSansMono.ttf",
                      dejavu_arch + "DejaVuSansMono.ttf"});
}

float px(float size) { return size * current_scale; }
ImVec2 px(float x, float y) { return ImVec2(x * current_scale, y * current_scale); }

ImU32 fade(ImU32 color, float alpha) {
    ImVec4 c = ImGui::ColorConvertU32ToFloat4(color);
    c.w *= alpha;
    return ImGui::ColorConvertFloat4ToU32(c);
}

static void set_color(ImGuiStyle* style, ImGuiCol index, ImU32 color) {
    style->Colors[index] = ImGui::ColorConvertU32ToFloat4(color);
}

void apply(bool dark, float scale) {
    colors = dark ? DARK : LIGHT;
    current_scale = scale;

    ImGuiStyle style;
    if (dark) {
        ImGui::StyleColorsDark(&style);
    } else {
        ImGui::StyleColorsLight(&style);
    }
    const Palette& p = colors;
    set_color(&style, ImGuiCol_Text, p.text);
    set_color(&style, ImGuiCol_TextDisabled, p.muted);
    set_color(&style, ImGuiCol_WindowBg, p.bg);
    set_color(&style, ImGuiCol_ChildBg, 0);
    set_color(&style, ImGuiCol_PopupBg, p.card);
    set_color(&style, ImGuiCol_Border, p.border);
    set_color(&style, ImGuiCol_FrameBg, p.card);
    set_color(&style, ImGuiCol_FrameBgHovered, p.panel);
    set_color(&style, ImGuiCol_FrameBgActive, p.border);
    set_color(&style, ImGuiCol_CheckMark, p.accent);
    set_color(&style, ImGuiCol_CheckboxSelectedBg, p.bg);
    set_color(&style, ImGuiCol_Button, p.card);
    set_color(&style, ImGuiCol_ButtonHovered, p.border);
    set_color(&style, ImGuiCol_ButtonActive, fade(p.accent, 0.35f));
    set_color(&style, ImGuiCol_Header, fade(p.accent, 0.35f));
    set_color(&style, ImGuiCol_HeaderHovered, fade(p.accent, 0.10f));
    set_color(&style, ImGuiCol_HeaderActive, fade(p.accent, 0.20f));
    set_color(&style, ImGuiCol_Separator, p.border);
    set_color(&style, ImGuiCol_SeparatorHovered, p.accent);
    set_color(&style, ImGuiCol_SeparatorActive, p.accent);
    set_color(&style, ImGuiCol_ScrollbarBg, 0);
    set_color(&style, ImGuiCol_ScrollbarGrab, p.border);
    set_color(&style, ImGuiCol_ScrollbarGrabHovered, fade(p.muted, 0.6f));
    set_color(&style, ImGuiCol_ScrollbarGrabActive, p.muted);
    set_color(&style, ImGuiCol_TableHeaderBg, 0);
    set_color(&style, ImGuiCol_TableBorderLight, p.border);
    set_color(&style, ImGuiCol_TableBorderStrong, p.border);
    set_color(&style, ImGuiCol_TableRowBg, 0);
    set_color(&style, ImGuiCol_TableRowBgAlt, p.panel);
    set_color(&style, ImGuiCol_InputTextCursor, p.text);
    set_color(&style, ImGuiCol_TextSelectedBg, fade(p.accent, 0.35f));
    set_color(&style, ImGuiCol_NavCursor, p.accent);
    set_color(&style, ImGuiCol_ModalWindowDimBg, IM_COL32(0, 0, 0, 120));

    style.WindowPadding = ImVec2(0, 0); // each view sets its own
    style.WindowBorderSize = 0;
    style.PopupRounding = 8;
    style.ChildRounding = 12;
    style.FrameRounding = 8;
    style.FramePadding = ImVec2(12, 6);
    style.FrameBorderSize = 1;
    style.ItemSpacing = ImVec2(8, 6);
    style.ItemInnerSpacing = ImVec2(8, 6);
    style.CellPadding = ImVec2(6, 0);
    style.ScrollbarSize = 12;
    style.ScaleAllSizes(scale);
    style.FontSizeBase = BODY;
    style.FontScaleDpi = scale;
    ImGui::GetStyle() = style;
}

// ---------------------------------------------------------------------------- widgets

void text(const std::string& s, ImU32 color, ImFont* font, float size) {
    ImGui::PushFont(font, size);
    ImGui::PushStyleColor(ImGuiCol_Text, color);
    ImGui::TextUnformatted(s.c_str());
    ImGui::PopStyleColor();
    ImGui::PopFont();
}

void text_wrapped(const std::string& s, ImU32 color, ImFont* font, float size) {
    ImGui::PushTextWrapPos(0);
    text(s, color, font, size);
    ImGui::PopTextWrapPos();
}

ImVec2 text_size(const std::string& s, ImFont* font, float size) {
    ImGui::PushFont(font, size);
    ImVec2 result = ImGui::CalcTextSize(s.c_str());
    ImGui::PopFont();
    return result;
}

std::string fit(const std::string& s, float width) {
    if (ImGui::CalcTextSize(s.c_str()).x <= width) return s;
    // The longest beginning that fits, by halving.
    int low = 0, high = utf8_length(s);
    while (low < high) {
        int middle = (low + high + 1) / 2;
        std::string cut = utf8_prefix(s, middle) + "…";
        if (ImGui::CalcTextSize(cut.c_str()).x <= width) {
            low = middle;
        } else {
            high = middle - 1;
        }
    }
    return utf8_prefix(s, low) + "…";
}

float button_width(const char* label) {
    return ImGui::CalcTextSize(label, nullptr, true).x + ImGui::GetStyle().FramePadding.x * 2;
}

bool toggle(const char* label, bool active) {
    ImGui::PushStyleColor(ImGuiCol_Button, active ? fade(colors.accent, 0.35f) : 0);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0);
    bool clicked = ImGui::Button(label);
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
    return clicked;
}

void tooltip(const std::string& s) {
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, px(10, 6));
    if (ImGui::BeginTooltip()) {
        ImGui::TextUnformatted(s.c_str());
        ImGui::EndTooltip();
    }
    ImGui::PopStyleVar();
}

float draw_pill(ImVec2 pos, const char* label, ImU32 color) {
    ImGui::PushFont(bold, SMALL);
    ImVec2 size = ImGui::CalcTextSize(label);
    ImVec2 padding = px(10, 3);
    float dot = px(8), gap = px(6);
    float width = padding.x * 2 + dot + gap + size.x;
    float height = padding.y * 2 + size.y;
    ImDrawList* draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(pos, ImVec2(pos.x + width, pos.y + height), fade(color, 0.16f), height / 2);
    draw->AddCircleFilled(ImVec2(pos.x + padding.x + dot / 2, pos.y + height / 2), dot / 2, color);
    draw->AddText(ImVec2(pos.x + padding.x + dot + gap, pos.y + padding.y), color, label);
    ImGui::PopFont();
    return width;
}

float badge_height() { return text_size("X", regular, SMALL).y + px(2) * 2; }

float draw_badge(ImVec2 pos, const std::string& label, ImU32 color, float max_width) {
    ImGui::PushFont(regular, SMALL);
    ImVec2 padding = px(7, 2);
    std::string shown = fit(label, max_width - padding.x * 2);
    ImVec2 size = ImGui::CalcTextSize(shown.c_str());
    ImVec2 end = ImVec2(pos.x + size.x + padding.x * 2, pos.y + size.y + padding.y * 2);
    ImDrawList* draw = ImGui::GetWindowDrawList();
    draw->AddRect(pos, end, fade(color, 0.5f), px(6), px(1));
    draw->AddText(ImVec2(pos.x + padding.x, pos.y + padding.y), color, shown.c_str());
    ImGui::PopFont();
    return end.x - pos.x;
}

void badge(const char* label, ImU32 color) {
    ImVec2 pos = ImGui::GetCursorScreenPos();
    float offset = (ImGui::GetFrameHeight() - badge_height()) / 2; // level with text beside it
    float width = draw_badge(ImVec2(pos.x, pos.y + offset), label, color, 10000);
    ImGui::Dummy(ImVec2(width, ImGui::GetFrameHeight()));
}

} // namespace theme
