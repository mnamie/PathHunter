# ph (the CLI), ph-gui (the same with a window) and ph_test (the unit tests), from src/.
#   cmake --preset debug      then  cmake --build --preset debug     -> build/Debug/ (Windows)
#   cmake --preset release    then  cmake --build --preset release   -> build/Release/
#   ctest --preset test       runs the unit tests
# On Linux and macOS the presets are unix-debug, unix-release and unix-test.
cmake_minimum_required(VERSION 3.25)
project(pathhunter VERSION 0.3.0 LANGUAGES C CXX)

option(PH_BUILD_GUI "Build ph-gui (needs OpenGL, and X11 and Wayland headers on Linux)" ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# The exes need no Visual C++ runtime DLLs: the runtime is linked into them.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
if(MSVC)
    # No exceptions (see ph_options): drop CMake's default /EHsc.
    string(REPLACE "/EHsc" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
endif()

# Our own code only: warnings are errors, no RTTI, no exceptions.
function(ph_options target)
    target_compile_definitions(${target} PRIVATE PH_VERSION="${PROJECT_VERSION}")
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /WX /GR- /EHs-c- /utf-8 /permissive-)
        target_compile_definitions(${target} PRIVATE _HAS_EXCEPTIONS=0 _CRT_SECURE_NO_WARNINGS UNICODE _UNICODE)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Werror -fno-rtti -fno-exceptions)
    endif()
endfunction()

# ---------------------------------------------------------------------------- core and CLI
# No third-party code here.

add_library(ph_core STATIC
    src/core/audit.cpp
    src/core/cleanplan.cpp
    src/core/common.cpp
    src/core/expandvars.cpp
    src/core/platform_posix.cpp
    src/core/platform_win.cpp
    src/core/source.cpp)
target_include_directories(ph_core PUBLIC src)
if(WIN32)
    target_link_libraries(ph_core PUBLIC advapi32 shell32 user32)
endif()
ph_options(ph_core)

add_executable(ph src/cli/main.cpp src/cli/args.cpp src/cli/clean.cpp src/cli/display.cpp)
target_link_libraries(ph PRIVATE ph_core)
ph_options(ph)

add_executable(ph_test
    src/test/test_main.cpp
    src/cli/args.cpp
    src/cli/args_test.cpp
    src/cli/display.cpp
    src/cli/display_test.cpp
    src/core/audit_test.cpp
    src/core/cleanplan_test.cpp
    src/core/expandvars_test.cpp
    src/core/source_test.cpp)
target_link_libraries(ph_test PRIVATE ph_core)
ph_options(ph_test)

enable_testing()
add_test(NAME unit_tests COMMAND ph_test)

# ---------------------------------------------------------------------------- GUI

if(PH_BUILD_GUI)
    # Downloaded into the build folder the first time it's configured. Each URL names a commit, so the
    # version only changes when we change it here.
    include(FetchContent)
    FetchContent_Declare(glfw # 3.5.1
        URL https://github.com/glfw/glfw/archive/d9d6f0f1f967807ffade6598ea9a631ebaf37a56.tar.gz)
    FetchContent_Declare(imgui # 1.93.1
        URL https://github.com/ocornut/imgui/archive/1ddd7ee13d12cf2663ca175141e38398fab39711.tar.gz)
    set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
    set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
    set(USE_MSVC_RUNTIME_LIBRARY_DLL OFF CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(glfw imgui)
    find_package(OpenGL REQUIRED)

    # ImGui has no CMake files of its own.
    add_library(imgui STATIC
        ${imgui_SOURCE_DIR}/imgui.cpp
        ${imgui_SOURCE_DIR}/imgui_draw.cpp
        ${imgui_SOURCE_DIR}/imgui_tables.cpp
        ${imgui_SOURCE_DIR}/imgui_widgets.cpp
        ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
        ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
        ${imgui_SOURCE_DIR}/misc/cpp/imgui_stdlib.cpp)
    target_include_directories(imgui SYSTEM PUBLIC
        ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends ${imgui_SOURCE_DIR}/misc/cpp)
    target_compile_definitions(imgui PUBLIC IMGUI_DISABLE_OBSOLETE_FUNCTIONS)
    target_link_libraries(imgui PUBLIC glfw OpenGL::GL ${CMAKE_DL_LIBS})

    add_executable(ph-gui
        src/gui/main.cpp
        src/gui/app.cpp
        src/gui/clean_view.cpp
        src/gui/theme.cpp)
    target_link_libraries(ph-gui PRIVATE ph_core imgui)
    ph_options(ph-gui)
    if(WIN32)
        # The icon and version info Explorer and Task Manager show.
        target_sources(ph-gui PRIVATE src/gui/ph-gui.rc)
        set_property(SOURCE src/gui/ph-gui.rc APPEND PROPERTY OBJECT_DEPENDS
            "${CMAKE_SOURCE_DIR}/assets/icon.ico")
        string(REPLACE "." "," PH_VERSION_COMMAS "${PROJECT_VERSION}")
        set_source_files_properties(src/gui/ph-gui.rc PROPERTIES COMPILE_DEFINITIONS
            "PH_VERSION_COMMAS=${PH_VERSION_COMMAS}")
        # No console window in release builds.
        set_target_properties(ph-gui PROPERTIES WIN32_EXECUTABLE $<NOT:$<CONFIG:Debug>>)
        if(MSVC)
            target_link_options(ph-gui PRIVATE $<$<NOT:$<CONFIG:Debug>>:/ENTRY:mainCRTStartup>)
        endif()
    endif()
endif()
