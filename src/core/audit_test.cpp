#include "core/audit.h"
#include "core/platform.h"
#include "test/test.h"

using namespace audit;

static const std::string SLASH = ON_WINDOWS ? "\\" : "/";

static std::vector<Path_Entry> scan(const String_List& paths) {
    const char separator[] = {PATH_SEP, 0};
    return audit::scan({}, join(paths, separator));
}

TEST(scan_ok) {
    std::string dir = make_temp_dir();
    std::vector<Path_Entry> entries = scan({dir});
    CHECK(entries.size() == 1);
    CHECK(entries[0].state == ENTRY_OK);
    delete_path(dir);
}

TEST(scan_dead) { CHECK(scan({"/this/path/does/not/exist/ever"})[0].state == ENTRY_DEAD); }

TEST(scan_empty_entry) {
    std::vector<Path_Entry> entries = scan({"/usr/bin", "", "/usr/local/bin"});
    CHECK(entries.size() == 3);
    CHECK(entries[1].state == ENTRY_EMPTY);
    CHECK_EQ(entries[1].path, "(empty entry)");
}

TEST(scan_duplicates) {
    std::string dir = make_temp_dir();
    std::vector<Path_Entry> entries = scan({dir, dir, dir + SLASH});
    CHECK(entries[0].state == ENTRY_OK);
    CHECK(entries[1].state == ENTRY_DUPLICATE);
    CHECK(entries[1].duplicate_index == 1);
    CHECK(entries[2].state == ENTRY_DUPLICATE);
    CHECK(entries[2].duplicate_index == 2);
    delete_path(dir);
}

TEST(scan_case) {
    std::vector<Path_Entry> entries = scan({"/no/such/dir", "/NO/such/dir"});
    CHECK(entries[1].state == (ON_WINDOWS ? ENTRY_DUPLICATE : ENTRY_DEAD));
}

TEST(scan_user_duplicate_attributed_to_user) {
    source::Source_Map sources;
    source::add(&sources, "/some/dir", "System");
    source::add(&sources, "/some/dir", "User");
    std::vector<Path_Entry> entries = audit::scan(sources, std::string("/some/dir") + PATH_SEP + "/some/dir");
    CHECK_EQ(entries[0].source, "System");
    CHECK_EQ(entries[1].source, "User");
}

TEST(scan_file) {
    std::string dir = make_temp_dir();
    std::string file = dir + SLASH + "somefile.txt";
    write_file(file, "hi");
    CHECK(scan({file})[0].state == ENTRY_FILE);
    delete_path(file);
    delete_path(dir);
}

TEST(scan_links) {
    std::string dir = make_temp_dir();
    std::string real = dir + SLASH + "real";
    std::string link = dir + SLASH + "link";
    make_dir(real);
    make_link(real, link);
    Path_Entry entry = scan({link})[0];
    CHECK(entry.state == ENTRY_SYMLINK);
    CHECK_EQ(entry.link_target, real);

    delete_path(real);
    CHECK(scan({link})[0].state == ENTRY_DANGLING);
    delete_path(link);
    delete_path(dir);
}

#ifndef _WIN32
TEST(scan_link_to_file_is_dangling) {
    std::string dir = make_temp_dir();
    write_file(dir + "/f", "x");
    make_link("f", dir + "/flink");
    CHECK(scan({dir + "/flink"})[0].state == ENTRY_DANGLING);
    delete_path(dir + "/f");
    delete_path(dir + "/flink");
    delete_path(dir);
}
#endif

#ifdef __APPLE__
TEST(scan_leaves_out_cryptexes) {
    std::vector<Path_Entry> entries =
        scan({"/usr/bin", "/var/run/com.apple.security.cryptexd/codex.system/bootstrap/usr/bin"});
    CHECK(entries.size() == 1);
    CHECK_EQ(entries[0].path, "/usr/bin");
}
#endif

TEST(is_dead_states) {
    CHECK(is_dead(ENTRY_DEAD));
    CHECK(is_dead(ENTRY_DANGLING));
    CHECK(is_dead(ENTRY_FILE));
    CHECK(!is_dead(ENTRY_OK));
    CHECK(!is_dead(ENTRY_SYMLINK));
    CHECK(!is_dead(ENTRY_DUPLICATE));
    CHECK(!is_dead(ENTRY_EMPTY));
}

TEST(strip_trailing_sep_keeps_roots) {
    if (ON_WINDOWS) {
        CHECK_EQ(strip_trailing_sep("C:\\"), "C:\\");
        CHECK_EQ(strip_trailing_sep("C:\\foo\\\\"), "C:\\foo");
        CHECK_EQ(strip_trailing_sep("C:\\foo/"), "C:\\foo");
    } else {
        CHECK_EQ(strip_trailing_sep("/"), "/");
        CHECK_EQ(strip_trailing_sep("/usr/bin//"), "/usr/bin");
    }
}
