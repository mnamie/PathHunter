#include "cli/args.h"
#include "test/test.h"

TEST(parse_default) {
    args::Config config = args::parse({});
    CHECK(config.command == args::COMMAND_AUDIT);
    CHECK(!config.no_color);
    CHECK(!config.only_dead);
}

TEST(parse_clean) { CHECK(args::parse({"clean"}).command == args::COMMAND_CLEAN); }

TEST(parse_help_short_circuits) {
    args::Config config = args::parse({"--only-dead", "--help", "clean"});
    CHECK(config.command == args::COMMAND_HELP);
    CHECK(config.only_dead);
}

TEST(parse_flags) {
    args::Config config = args::parse({"--no-color", "-d"});
    CHECK(config.no_color);
    CHECK(config.only_dead);
}

TEST(parse_unknown_args_ignored) { CHECK(args::parse({"--bogus"}).command == args::COMMAND_AUDIT); }

TEST(help_text_has_name_and_commands) {
    CHECK(contains(args::help_text(), "Path Hunter"));
    CHECK(contains(args::help_text(), "clean"));
}
