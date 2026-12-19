#include "cli/display.h"
#include "test/test.h"

static audit::Path_Entry entry(const char* path, audit::Entry_State state) {
    audit::Path_Entry e;
    e.path = path;
    e.state = state;
    if (state == audit::ENTRY_DUPLICATE) e.duplicate_index = 1;
    return e;
}

TEST(truncate_short) { CHECK_EQ(display::truncate("hello", 10), "hello"); }
TEST(truncate_long) { CHECK_EQ(display::truncate("abcdefghij", 5), "abcd…"); }
TEST(truncate_non_ascii_between_characters) { CHECK_EQ(display::truncate("ñññññ", 3), "ññ…"); }

TEST(pad_right_pads_and_never_truncates) {
    CHECK_EQ(display::pad_right("hi", 5), "hi   ");
    CHECK_EQ(display::pad_right("hello", 3), "hello");
    CHECK_EQ(display::pad_right("ñ", 3), "ñ  ");
}

TEST(detail_ok) { CHECK_EQ(display::detail(entry("/usr/bin", audit::ENTRY_OK)), ""); }

TEST(detail_duplicate) {
    CHECK_EQ(display::detail(entry("/usr/bin", audit::ENTRY_DUPLICATE)), "  [duplicate #1]");
}

TEST(detail_symlink) {
    audit::Path_Entry e = entry("/usr/bin", audit::ENTRY_SYMLINK);
    e.link_target = "/real/bin";
    CHECK_EQ(display::detail(e), "  [→ /real/bin]");
}

TEST(detail_dangling) { CHECK(contains(display::detail(entry("/x", audit::ENTRY_DANGLING)), "dangling")); }

TEST(detail_empty) {
    CHECK(contains(display::detail(entry("(empty entry)", audit::ENTRY_EMPTY)), "current directory"));
}

TEST(render_plain) {
    std::string line = "  ";
    for (int i = 0; i < 68; i++) line += "─";
    CHECK_EQ(display::render({entry("/usr/bin", audit::ENTRY_OK)}, true, false),
             "  Path Hunter  " PH_VERSION "\n"
             "  Scanning $PATH — 1 entries\n" +
             line + "\n"
             "  ✓  /usr/bin  \n" +
             line + "\n"
             "  Summary   1 ok  ·  0 dead\n");
}

TEST(render_only_dead_filters) {
    std::string out =
        display::render({entry("/usr/bin", audit::ENTRY_OK), entry("/dead/bin", audit::ENTRY_DEAD)}, true, true);
    CHECK(contains(out, "/dead/bin"));
    CHECK(!contains(out, "/usr/bin"));
    CHECK(contains(out, "(showing dead only)"));
}

TEST(render_colored) {
    std::string out =
        display::render({entry("/usr/bin", audit::ENTRY_OK), entry("/bad/path", audit::ENTRY_DEAD)}, false, false);
    CHECK(contains(out, "\x1b[31m\x1b[1m  ✗  \x1b[0m\x1b[31m\x1b[1m/bad/path\x1b[0m"));
    CHECK(contains(out, "  Summary   1 ok\x1b[2m  ·  \x1b[0m\x1b[31m\x1b[1m1 dead\x1b[0m\n\n"));
}

TEST(render_colored_all_healthy_summary) {
    std::string out =
        display::render({entry("/usr/bin", audit::ENTRY_OK), entry("/usr/bin", audit::ENTRY_DUPLICATE)}, false, false);
    CHECK(contains(out, "  Summary   \x1b[32m\x1b[1m1 ok  ·  1 duplicates\x1b[0m\n\n"));
}
