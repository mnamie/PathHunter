#include "core/source.h"
#include "test/test.h"

using namespace source;

static std::string label_of(const Source_Map& map, const char* key) {
    const Source* found = find(map, key);
    return found ? found->label : "";
}

static Source_Map parse_line(const char* line) {
    Source_Map map;
    parse_path_line(&map, line, "~/.bashrc", "/home/user");
    return map;
}

TEST(map_first_label_stays) {
    Source_Map map;
    add(&map, "/usr/bin", "first");
    add(&map, "/usr/bin", "second");
    CHECK_EQ(label_of(map, "/usr/bin"), "first");
}

TEST(map_missing_key) { CHECK(find({}, "/nonexistent") == nullptr); }

TEST(map_is_user) {
    Source_Map map;
    add(&map, "c:\\a", "System");
    CHECK(!find(map, "c:\\a")->is_user);
    add(&map, "c:\\a", "User");
    CHECK_EQ(label_of(map, "c:\\a"), "System");
    CHECK(find(map, "c:\\a")->is_user);
}

TEST(expand_home_tilde) {
    CHECK_EQ(expand_home("~", "/home/user"), "/home/user");
    CHECK_EQ(expand_home("~/bin", "/home/user"), "/home/user/bin");
}

TEST(expand_home_var) {
    CHECK_EQ(expand_home("$HOME/bin", "/home/user"), "/home/user/bin");
    CHECK_EQ(expand_home("${HOME}/bin", "/home/user"), "/home/user/bin");
}

TEST(expand_home_leaves_the_rest) {
    CHECK_EQ(expand_home("$CARGO_HOME/bin", "/home/user"), "$CARGO_HOME/bin");
    CHECK_EQ(expand_home("${HOME/bin", "/h"), "${HOME/bin");
}

TEST(path_line_export) {
    Source_Map map = parse_line("export PATH=/usr/bin:/usr/local/bin/");
    CHECK_EQ(label_of(map, "/usr/bin"), "~/.bashrc");
    CHECK_EQ(label_of(map, "/usr/local/bin"), "~/.bashrc");
}

TEST(path_line_no_export) { CHECK_EQ(label_of(parse_line("PATH=/opt/bin"), "/opt/bin"), "~/.bashrc"); }
TEST(path_line_keeps_root) { CHECK_EQ(label_of(parse_line("PATH=/"), "/"), "~/.bashrc"); }

TEST(path_line_skips_path_var) {
    Source_Map map = parse_line("export PATH=/usr/bin:$PATH");
    CHECK(map.size() == 1);
    CHECK_EQ(label_of(map, "/usr/bin"), "~/.bashrc");
}

TEST(path_line_skips_unresolved_var) { CHECK(parse_line("export PATH=$UNKNOWN_PH_TEST_VAR/bin").empty()); }
TEST(path_line_strips_quotes) { CHECK_EQ(label_of(parse_line("export PATH=\"/usr/bin\""), "/usr/bin"), "~/.bashrc"); }

TEST(path_line_inline_comment) {
    CHECK_EQ(label_of(parse_line("export PATH=/usr/bin # added by installer"), "/usr/bin"), "~/.bashrc");
}

TEST(path_line_ignores_comments) { CHECK(parse_line("# PATH=/usr/bin").empty()); }

TEST(shell_config_file) {
    std::string dir = make_temp_dir();
    std::string file = dir + "/.bashrc";
    write_file(file, "# hello\nexport PATH=/custom/tool/bin:$PATH\r\n");
    Source_Map map;
    parse_shell_config(&map, file, "~/.bashrc", dir);
    CHECK_EQ(label_of(map, "/custom/tool/bin"), "~/.bashrc");
    delete_path(file);
    delete_path(dir);
}

TEST(paths_file_one_per_line) {
    std::string dir = make_temp_dir();
    std::string file = dir + "/10-cryptex";
    write_file(file, "/usr/bin\n\n# comment\n/usr/local/bin/\n");
    Source_Map map;
    parse_paths_file(&map, file, "/etc/paths.d/10-cryptex");
    CHECK(map.size() == 2);
    CHECK_EQ(label_of(map, "/usr/bin"), "/etc/paths.d/10-cryptex");
    CHECK_EQ(label_of(map, "/usr/local/bin"), "/etc/paths.d/10-cryptex");
    delete_path(file);
    delete_path(dir);
}

TEST(paths_file_missing) {
    Source_Map map;
    parse_paths_file(&map, "/this/does/not/exist", "nowhere");
    CHECK(map.empty());
}
