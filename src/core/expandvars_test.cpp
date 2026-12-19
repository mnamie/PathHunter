#include "core/expandvars.h"
#include "test/test.h"

static bool test_env(const std::string& name, std::string* value) {
    if (name == "FOO") {
        *value = "BAR";
        return true;
    }
    if (name == "FOO_BAR") {
        *value = "BAZ";
        return true;
    }
    return false;
}

static std::string posix(const char* s) { return expandvars::posix(s, test_env); }
static std::string windows(const char* s) { return expandvars::windows(s, test_env); }

TEST(posix_no_dollar) { CHECK_EQ(posix("plain/path"), "plain/path"); }
TEST(posix_bare_var) { CHECK_EQ(posix("$FOO/bin"), "BAR/bin"); }
TEST(posix_braced_var) { CHECK_EQ(posix("${FOO}/bin"), "BAR/bin"); }
TEST(posix_name_with_underscore) { CHECK_EQ(posix("$FOO_BAR/bin"), "BAZ/bin"); }
TEST(posix_name_ends_at_hyphen) { CHECK_EQ(posix("$FOO-BAR/bin"), "BAR-BAR/bin"); }
TEST(posix_unresolved_braced_var) { CHECK_EQ(posix("${UNKNOWN}/bin"), "${UNKNOWN}/bin"); }
TEST(posix_unresolved_bare_var) { CHECK_EQ(posix("$UNKNOWN/bin"), "$UNKNOWN/bin"); }
TEST(posix_unterminated_brace) { CHECK_EQ(posix("${NOCLOSE/bin"), "${NOCLOSE/bin"); }
TEST(posix_lone_dollar) { CHECK_EQ(posix("a$/b$"), "a$/b$"); }
TEST(posix_reads_real_environment) { CHECK(expandvars::posix("$PATH") != "$PATH"); }

TEST(windows_nothing_to_expand) { CHECK_EQ(windows("plain/path"), "plain/path"); }
TEST(windows_percent_var) { CHECK_EQ(windows("%FOO%\\bin"), "BAR\\bin"); }
TEST(windows_unresolved_percent_var) { CHECK_EQ(windows("%UNKNOWN%\\bin"), "%UNKNOWN%\\bin"); }
TEST(windows_unterminated_percent) { CHECK_EQ(windows("%NOCLOSE\\bin"), "%NOCLOSE\\bin"); }
TEST(windows_double_percent) { CHECK_EQ(windows("a%%b"), "a%b"); }
TEST(windows_lone_percent) { CHECK_EQ(windows("100%done"), "100%done"); }
TEST(windows_bare_var) { CHECK_EQ(windows("$FOO/bin"), "BAR/bin"); }
TEST(windows_braced_var) { CHECK_EQ(windows("${FOO}/bin"), "BAR/bin"); }
TEST(windows_unresolved_braced_var) { CHECK_EQ(windows("${UNKNOWN}/bin"), "${UNKNOWN}/bin"); }
TEST(windows_unresolved_bare_var) { CHECK_EQ(windows("$UNKNOWN/bin"), "$UNKNOWN/bin"); }
TEST(windows_double_dollar) { CHECK_EQ(windows("$$literal"), "$literal"); }
TEST(windows_name_includes_hyphens) { CHECK_EQ(windows("$FOO-BAR/bin"), "$FOO-BAR/bin"); }
TEST(windows_unterminated_brace) { CHECK_EQ(windows("${NOCLOSE/bin"), "${NOCLOSE/bin"); }
TEST(windows_quoted_text_stays) { CHECK_EQ(windows("'%FOO%'\\%FOO%"), "'%FOO%'\\BAR"); }
TEST(windows_unterminated_quote) { CHECK_EQ(windows("%FOO%'%FOO%"), "BAR'%FOO%"); }

TEST(non_ascii_passes_through) {
    CHECK_EQ(windows("C:\\Ünïcødé\\%FOO%"), "C:\\Ünïcødé\\BAR");
    CHECK_EQ(posix("/opt/ñ/$FOO"), "/opt/ñ/BAR");
}
