# Path Hunter

A cross-platform `PATH` auditor. Scans each entry in your `PATH` and reports dead directories, duplicates, symlinks, and empty entries — with colored output and, where possible, the config source that added each entry.

**Windows** — annotates entries as `User` or `System` based on the registry.
**Unix** — traces entries back to the shell config file that set them (`.bashrc`, `.zshrc`, etc.).

There's also **`ph-gui`**, a desktop app with the same audit as a searchable, filterable table and, on Windows, a clean-up panel: tick the dead/duplicate entries to remove, review them in a confirmation dialog, and apply.

## Requirements

[CMake](https://cmake.org) 3.25 or later and a C++17 compiler:

- **Windows** — Visual Studio 2022 or its Build Tools, with the C++ workload.
- **Linux, macOS** — GCC or Clang, and Make. `ph-gui` also needs the X11, Wayland and OpenGL headers on Linux; on Debian and Ubuntu: `apt install pkg-config libwayland-dev libxkbcommon-dev xorg-dev libgl-dev`.

`ph` uses only the standard library and the operating system. `ph-gui` uses [Dear ImGui](https://github.com/ocornut/imgui) and [GLFW](https://www.glfw.org), which CMake downloads the first time you configure a build folder. On Windows both are single `.exe` files that need no Visual C++ runtime.

## Build

Windows (the programs end up in `build\Release\`):

```sh
cmake --preset release
cmake --build --preset release
```

Linux and macOS (in `build/unix-release/`):

```sh
cmake --preset unix-release
cmake --build --preset unix-release
```

Add `-DPH_BUILD_GUI=OFF` to the first command to build only `ph`, which downloads nothing.

## Development

```sh
cmake --preset debug            # unix-debug on Linux and macOS
cmake --build --preset debug    # unix-debug
ctest --preset test             # unix-test
build/Debug/ph_test.exe source  # only the tests with "source" in their names
```

`CPP_STYLE_GUIDE.md` says which parts of C++ this project uses.

## Usage

```
ph [clean] [--only-dead] [--no-color] [--help]

  clean             Remove dead entries from PATH (Windows only)
  --only-dead, -d   Show only dead/missing entries
  --no-color,  -n   Plain text output (no ANSI colors)
  --help,      -h   Show this help
```

## Architecture

```
src/core/             what ph and ph-gui share; no third-party code
├── common            string helpers
├── platform          the operating system: environment, files, console, registry
│                       (platform_win.cpp and platform_posix.cpp)
├── expandvars        $VAR and %VAR% expansion, matching CPython's
├── source            where each entry was set: shell config files or the registry
├── audit             scan(): classifies each PATH entry
└── cleanplan         what can be removed from the registry values, and the result

src/cli/              ph
├── main.cpp          entry point
├── args              the command line
├── display           the audit report
└── clean             `ph clean`: report, y/N questions, registry writes

src/gui/              ph-gui
├── main.cpp          the window and frame loop
├── app               state, top bar, summary cards, filters, entry table
├── clean_view.cpp    clean-up panel and confirmation dialog
└── theme             colors, fonts and small widgets

src/test/             the test runner; tests are the *_test.cpp files beside the code
```

## Output legend

| Symbol | Meaning |
|--------|---------|
| `✓` | Directory exists |
| `~` | Symlink to an existing directory |
| `⚠` | Duplicate entry |
| `✗` | Dead — directory missing, dangling symlink, or a file |
| `!` | Empty entry (means current directory — security risk) |
