#include "core/cleanplan.h"
#include "test/test.h"

using namespace cleanplan;

static audit::Path_Entry entry(const char* path, audit::Entry_State state) {
    audit::Path_Entry e;
    e.path = path;
    e.state = state;
    return e;
}

TEST(find_duplicates_none) { CHECK(find_duplicates({"C:\\a", "C:\\b", "C:\\c"}).empty()); }

TEST(find_duplicates_counts_extra) {
    std::vector<Duplicate> got = find_duplicates({"C:\\a", "C:\\b", "C:\\a", "C:\\a"});
    CHECK(got.size() == 1);
    CHECK_EQ(got[0].key, "c:\\a");
    CHECK_EQ(got[0].display, "C:\\a");
    CHECK(got[0].extra == 2);
}

TEST(find_duplicates_shows_first_casing) {
    std::vector<Duplicate> got = find_duplicates({"C:\\Foo", "c:\\foo", "C:\\Bar"});
    CHECK(got.size() == 1);
    CHECK_EQ(got[0].display, "C:\\Foo");
    CHECK(got[0].extra == 1);
}

TEST(dedup_keeps_first) {
    String_List want = {"C:\\Foo", "C:\\Bar"};
    CHECK(dedup({"C:\\Foo", "C:\\Bar", "c:\\foo", "C:\\Bar\\"}) == want);
}

TEST(dedup_only_selected) {
    String_List want = {"C:\\Foo", "C:\\Bar", "C:\\Bar\\"};
    CHECK(dedup({"C:\\Foo", "C:\\Bar", "c:\\foo", "C:\\Bar\\"}, {"c:\\foo"}) == want);
}

TEST(total_extra_adds_up) { CHECK(total_extra({{"", "", 2}, {"", "", 1}, {"", "", 3}}) == 6); }

TEST(without_compares_keys) {
    String_List want = {"C:\\Live"};
    CHECK(without({"C:\\Dead", "C:\\Live"}, segment_keys({"c:\\dead\\"})) == want);
}

TEST(removed_handles_duplicates) {
    String_List want = {"a", "a"};
    CHECK(removed({"a", "b", "a", "c", "a"}, {"a", "b", "c"}) == want);
}

TEST(removed_nothing) { CHECK(removed({"a", "b"}, {"a", "b"}).empty()); }

TEST(plan_splits_dead_by_hive) {
    std::vector<audit::Path_Entry> entries = {
        entry("C:\\UserDead", audit::ENTRY_DEAD),
        entry("C:\\SysDead\\", audit::ENTRY_DANGLING),
        entry("C:\\ShellDead", audit::ENTRY_FILE),
        entry("C:\\Live", audit::ENTRY_OK),
    };
    Plan plan = build_plan(entries, {"C:\\userdead", "C:\\Shared"}, {"C:\\SysDead", "C:\\shared\\", "C:\\X", "c:\\x"},
                           false);
    CHECK(plan.dead.size() == 3);
    CHECK_EQ(plan.user_dead[0].path, "C:\\UserDead");
    CHECK_EQ(plan.system_dead[0].path, "C:\\SysDead\\");
    CHECK_EQ(plan.shell_dead[0].path, "C:\\ShellDead");
    CHECK(plan.user_redundant == String_List{"C:\\Shared"});
    CHECK(plan.user_duplicates.empty());
    CHECK_EQ(plan.system_duplicates[0].key, "c:\\x");
    CHECK(any_issue(plan));
    CHECK(any_actionable(plan));
}

TEST(plan_system_needs_admin) {
    std::vector<audit::Path_Entry> entries = {entry("C:\\SysDead", audit::ENTRY_DEAD)};
    CHECK(!any_actionable(build_plan(entries, {}, {"C:\\SysDead"}, false)));
    CHECK(any_actionable(build_plan(entries, {}, {"C:\\SysDead"}, true)));
}

TEST(apply_skips_system_without_admin) {
    Registry_Paths paths = {{"C:\\Dead", "C:\\A", "C:\\A"}, {"C:\\SysDead", "C:\\B", "C:\\B"}};
    Selection selection;
    selection.user_dead = {"c:\\dead"};
    selection.system_dead = {"c:\\sysdead"};
    selection.user_duplicates = {"c:\\a"};
    selection.system_duplicates = {"c:\\b"};

    Registry_Paths result = apply(paths, false, selection);
    CHECK(result.user == String_List{"C:\\A"});
    CHECK(result.system == paths.system);

    result = apply(paths, true, selection);
    CHECK(result.system == String_List{"C:\\B"});
}

// C:\Gone is dead in both values. Once it's removed from System, the User copy isn't redundant.
TEST(apply_finds_redundant_after_system_dead) {
    Registry_Paths paths = {{"C:\\Gone", "C:\\Shared"}, {"C:\\Gone", "C:\\Shared"}};
    Selection selection;
    selection.system_dead = {"c:\\gone"};
    selection.user_redundant = {"c:\\gone", "c:\\shared"};
    Registry_Paths result = apply(paths, true, selection);
    CHECK(result.user == String_List{"C:\\Gone"});
    CHECK(result.system == String_List{"C:\\Shared"});
}

TEST(apply_empty_selection) {
    Registry_Paths paths = {{"C:\\A", "C:\\A"}, {"C:\\A"}};
    Registry_Paths result = apply(paths, true, {});
    CHECK(result.user == paths.user);
    CHECK(result.system == paths.system);
}
