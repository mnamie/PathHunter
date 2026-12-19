// `ph`: audits PATH, or cleans it. See args.cpp for the options.

#include "cli/args.h"
#include "cli/clean.h"
#include "cli/display.h"
#include "core/platform.h"

int main(int argc, char** argv) {
    String_List arguments;
    for (int i = 1; i < argc; i++) arguments.push_back(argv[i]);
    args::Config config = args::parse(arguments);
    if (config.command == args::COMMAND_HELP) return platform::write_stdout(args::help_text()) ? 0 : 1;

    if (!config.no_color) config.no_color = !platform::setup_console();
    if (config.command == args::COMMAND_CLEAN) return clean::run();

    std::string path;
    platform::get_env("PATH", &path);
    if (path.empty()) {
        platform::write_stderr("ph: PATH is not set or empty\n");
        return 1;
    }
    std::vector<audit::Path_Entry> entries = audit::scan(source::load(), path);
    if (!platform::write_stdout(display::render(entries, config.no_color, config.only_dead))) {
        platform::write_stderr("ph: error: can't write the output\n");
        return 1;
    }
    return 0;
}
