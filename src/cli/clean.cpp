#include "cli/clean.h"

#include "core/cleanplan.h"
#include "core/platform.h"

#include <cstdio>
#include <cstdlib>

namespace clean {

static void print(const std::string& text) { platform::write_stdout(text); }

// Asks a yes/no question. Ends the program if there's no answer (Ctrl-Z, or the end of a pipe).
static bool confirm(const std::string& question) {
    print(question + " [y/N] ");
    std::string line;
    int c = getchar();
    if (c == EOF) {
        print("\n");
        exit(0);
    }
    while (c != EOF && c != '\n') {
        line += (char)c;
        c = getchar();
    }
    std::string answer = trim(line);
    return answer == "y" || answer == "Y";
}

static void print_dead(const std::vector<audit::Path_Entry>& entries, const std::string& title) {
    if (entries.empty()) return;
    print("  " + title + "\n");
    for (const audit::Path_Entry& entry : entries) print("    ✗  " + entry.path + "\n");
    print("\n");
}

static void print_duplicates(const std::vector<cleanplan::Duplicate>& duplicates, const std::string& title) {
    if (duplicates.empty()) return;
    int total = cleanplan::total_extra(duplicates);
    print(title + str_fmt(" (%d extra %s):\n\n", total, cleanplan::copy_noun(total)));
    for (const cleanplan::Duplicate& duplicate : duplicates) {
        print("    ⚠  " + duplicate.display + str_fmt("  (%d copies)\n", duplicate.extra + 1));
    }
    print("\n");
}

static void print_report(const cleanplan::Plan& plan) {
    std::string system_note = plan.admin ? "" : "  ⚠ requires administrator — will be skipped";

    if (!plan.dead.empty()) print("Dead entries:\n\n");
    print_dead(plan.user_dead, "[User]");
    print_dead(plan.system_dead, "[System]" + system_note);
    print_dead(plan.shell_dead, "[Shell-injected — not in registry, skipped]");

    if (!plan.user_redundant.empty()) {
        print("Redundant User PATH entries (already in System PATH):\n\n");
        for (const std::string& segment : plan.user_redundant) print("    ⚠  " + segment + "\n");
        print("\n");
    }

    print_duplicates(plan.user_duplicates, "Duplicate entries within User PATH");
    print_duplicates(plan.system_duplicates, "Duplicate entries within System PATH" + system_note);
}

int run() {
    if (!ON_WINDOWS) {
        print("ph: clean is only supported on Windows\n");
        return 1;
    }
    std::string path;
    platform::get_env("PATH", &path);
    if (path.empty()) {
        print("ph: PATH is not set or empty\n");
        return 1;
    }

    std::vector<audit::Path_Entry> entries = audit::scan(source::load(), path);
    bool admin = platform::is_admin();
    String_List user = platform::read_user_path();
    String_List system = platform::read_system_path();
    cleanplan::Plan plan = cleanplan::build_plan(entries, user, system, admin);

    if (!cleanplan::any_issue(plan)) {
        print("Nothing to clean.\n");
        return 0;
    }
    print_report(plan);

    const char* admin_hint = "Re-run as administrator to remove System PATH entries.\n";
    if (!cleanplan::any_actionable(plan)) {
        if (!plan.system_dead.empty() || !plan.system_duplicates.empty()) print(admin_hint);
        return 0;
    }

    // Each step writes its result right away, so stopping at a later question keeps it.
    bool changed = false;

    if (!plan.user_dead.empty()) {
        int count = (int)plan.user_dead.size();
        const char* noun = cleanplan::entry_noun(count);
        if (confirm(str_fmt("Remove %d dead User PATH %s?", count, noun))) {
            user = cleanplan::without(user, cleanplan::entry_keys(plan.user_dead));
            platform::write_user_path(user);
            changed = true;
            print(str_fmt("Removed %d dead %s.\n", count, noun));
        }
    }

    if (admin && !plan.system_dead.empty()) {
        int count = (int)plan.system_dead.size();
        const char* noun = cleanplan::entry_noun(count);
        if (confirm(str_fmt("Remove %d dead System PATH %s?", count, noun))) {
            system = cleanplan::without(system, cleanplan::entry_keys(plan.system_dead));
            platform::write_system_path(system);
            changed = true;
            print(str_fmt("Removed %d dead %s.\n", count, noun));
        }
    }

    // The rest is looked up again, since removing dead entries may have changed it.
    String_List redundant = cleanplan::find_redundant(user, system);
    if (!redundant.empty()) {
        int count = (int)redundant.size();
        const char* noun = cleanplan::entry_noun(count);
        if (confirm(str_fmt("Remove %d User PATH %s already in System PATH?", count, noun))) {
            user = cleanplan::without(user, cleanplan::segment_keys(redundant));
            platform::write_user_path(user);
            changed = true;
            print(str_fmt("Removed %d redundant %s.\n", count, noun));
        }
    }

    int user_extra = cleanplan::total_extra(cleanplan::find_duplicates(user));
    if (user_extra > 0) {
        const char* noun = cleanplan::copy_noun(user_extra);
        if (confirm(str_fmt("Remove %d extra %s within User PATH?", user_extra, noun))) {
            user = cleanplan::dedup(user);
            platform::write_user_path(user);
            changed = true;
            print(str_fmt("Removed %d extra %s.\n", user_extra, noun));
        }
    }

    int system_extra = cleanplan::total_extra(cleanplan::find_duplicates(system));
    if (admin && system_extra > 0) {
        const char* noun = cleanplan::copy_noun(system_extra);
        if (confirm(str_fmt("Remove %d extra %s within System PATH?", system_extra, noun))) {
            system = cleanplan::dedup(system);
            platform::write_system_path(system);
            changed = true;
            print(str_fmt("Removed %d extra %s.\n", system_extra, noun));
        }
    }

    if (changed) {
        platform::broadcast_env_change();
        print("PATH updated. Restart your shell for changes to take effect.\n");
    } else if (!plan.system_dead.empty() && !admin) {
        print(admin_hint);
    }
    return 0;
}

} // namespace clean
