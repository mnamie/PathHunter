#include "cli/args.h"

namespace args {

Config parse(const String_List& arguments) {
    Config config;
    for (const std::string& arg : arguments) {
        if (arg == "clean") {
            config.command = COMMAND_CLEAN;
        } else if (arg == "--help" || arg == "-h") {
            config.command = COMMAND_HELP;
            return config;
        } else if (arg == "--no-color" || arg == "-n") {
            config.no_color = true;
        } else if (arg == "--only-dead" || arg == "-d") {
            config.only_dead = true;
        }
    }
    return config;
}

std::string help_text() {
    return "Path Hunter  " PH_VERSION "\n"
           "\n"
           "Usage: ph [clean] [--only-dead] [--no-color] [--help]\n"
           "\n"
           "  clean             Remove dead entries from PATH (Windows only)\n"
           "  --only-dead, -d   Show only dead/missing entries\n"
           "  --no-color,  -n   Plain text output (no ANSI colors)\n"
           "  --help,      -h   Show this help\n"
           "\n";
}

} // namespace args
