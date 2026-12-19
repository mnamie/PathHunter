// `ph-gui`: opens the window and runs the frame loop. The views are in app.cpp and clean_view.cpp.

#include "core/platform.h"
#include "gui/app.h"
#include "gui/icon_pixels.h"
#include "gui/theme.h"

#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include <GLFW/glfw3.h>

static app::App state;
static float applied_scale = 0;

static void draw_frame(GLFWwindow* window) {
    float scale = ImGui_ImplGlfw_GetContentScaleForWindow(window);
    if (scale != applied_scale || state.theme_changed) { // the window may have moved to another monitor
        theme::apply(state.dark, scale);
        applied_scale = scale;
        state.theme_changed = false;
    }

    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();
    app::frame(&state);
    ImGui::Render();

    int width, height;
    glfwGetFramebufferSize(window, &width, &height);
    glViewport(0, 0, width, height);
    glClear(GL_COLOR_BUFFER_BIT);
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    glfwSwapBuffers(window);
}

static void report_error(const char* what) {
    const char* reason = nullptr;
    glfwGetError(&reason);
    platform::show_error(str_fmt("%s: %s", what, reason ? reason : "unknown error"));
}

int main() {
    if (!glfwInit()) {
        report_error("Can't start the window system");
        return 1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
#ifdef __APPLE__
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 2);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
#else
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
#endif
    glfwWindowHint(GLFW_SCALE_TO_MONITOR, GLFW_TRUE);
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE); // until there's something to show
    GLFWwindow* window = glfwCreateWindow(1180, 740, "Path Hunter", nullptr, nullptr);
    if (!window) {
        report_error("Can't open an OpenGL window");
        glfwTerminate();
        return 1;
    }
    if (!ON_WINDOWS) { // there it comes from ph-gui.rc
        GLFWimage icon = {ICON_SIZE, ICON_SIZE, (unsigned char*)ICON_PIXELS};
        glfwSetWindowIcon(window, 1, &icon); // macOS and Wayland don't have window icons, and ignore it
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr; // don't leave an imgui.ini in the current directory
    ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init();
    theme::load_fonts();
    app::init(&state);

    float scale = ImGui_ImplGlfw_GetContentScaleForWindow(window);
    glfwSetWindowSizeLimits(window, (int)(760 * scale), (int)(440 * scale), GLFW_DONT_CARE, GLFW_DONT_CARE);
    // Windows blocks the loop below while the window is being resized, so draw from here then.
    glfwSetWindowRefreshCallback(window, draw_frame);
    draw_frame(window);
    glfwShowWindow(window);

    // Draws only when something happens, plus twice a second for what changes by itself (tooltips,
    // the text cursor, the status message). ImGui needs a few frames to settle after each event.
    const double IDLE_WAIT = 0.5;
    int frames_left = 3;
    while (!glfwWindowShouldClose(window)) {
        if (frames_left > 0) {
            glfwPollEvents();
            frames_left--;
        } else {
            double start = glfwGetTime();
            glfwWaitEventsTimeout(IDLE_WAIT);
            if (glfwGetTime() - start < IDLE_WAIT) frames_left = 3;
        }
        if (!glfwGetWindowAttrib(window, GLFW_ICONIFIED)) draw_frame(window);
    }

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
