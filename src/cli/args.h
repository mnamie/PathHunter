// The command line of `ph`.
#pragma once

#include "core/common.h"

namespace args {

enum Command {
    COMMAND_AUDIT,
    COMMAND_CLEAN,
    COMMAND_HELP,
};

struct Config {
    Command command = COMMAND_AUDIT;
    bool no_color = false;
    bool only_dead = false;
};

// Without the program name. Unknown arguments are ignored, and so is everything after --help.
Config parse(const String_List& arguments);
std::string help_text();

} // namespace args
