#include "core/cleanplan.h"

#include "core/expandvars.h"

namespace cleanplan {

std::string segment_key(const std::string& segment) {
    return to_lower_ascii(strip_trailing_seps_win(expandvars::windows(segment)));
}

std::string entry_key(const audit::Path_Entry& entry) { return to_lower_ascii(strip_trailing_seps_win(entry.path)); }

String_List segment_keys(const String_List& segments) {
    String_List keys;
    for (const std::string& segment : segments) keys.push_back(segment_key(segment));
    return keys;
}

String_List entry_keys(const std::vector<audit::Path_Entry>& entries) {
    String_List keys;
    for (const audit::Path_Entry& entry : entries) keys.push_back(entry_key(entry));
    return keys;
}

std::vector<Duplicate> find_duplicates(const String_List& segments) {
    std::vector<Duplicate> all; // every distinct segment
    for (const std::string& segment : segments) {
        std::string key = segment_key(segment);
        bool found = false;
        for (Duplicate& other : all) {
            if (other.key != key) continue;
            other.extra++;
            found = true;
            break;
        }
        if (!found) all.push_back({key, strip_trailing_seps_win(expandvars::windows(segment)), 0});
    }
    std::vector<Duplicate> duplicates;
    for (const Duplicate& duplicate : all) {
        if (duplicate.extra > 0) duplicates.push_back(duplicate);
    }
    return duplicates;
}

int total_extra(const std::vector<Duplicate>& duplicates) {
    int total = 0;
    for (const Duplicate& duplicate : duplicates) total += duplicate.extra;
    return total;
}

String_List find_redundant(const String_List& user, const String_List& system) {
    String_List system_keys = segment_keys(system);
    String_List redundant;
    for (const std::string& segment : user) {
        if (contains(system_keys, segment_key(segment))) redundant.push_back(segment);
    }
    return redundant;
}

String_List without(const String_List& segments, const String_List& keys) {
    String_List kept;
    for (const std::string& segment : segments) {
        if (!contains(keys, segment_key(segment))) kept.push_back(segment);
    }
    return kept;
}

String_List dedup(const String_List& segments, const String_List& keys) {
    String_List kept;
    String_List seen;
    for (const std::string& segment : segments) {
        std::string key = segment_key(segment);
        if (contains(seen, key) && contains(keys, key)) continue;
        seen.push_back(key);
        kept.push_back(segment);
    }
    return kept;
}

String_List dedup(const String_List& segments) { return dedup(segments, segment_keys(segments)); }

String_List removed(const String_List& before, const String_List& after) {
    String_List gone;
    size_t next = 0;
    for (const std::string& segment : before) {
        if (next < after.size() && after[next] == segment) {
            next++;
        } else {
            gone.push_back(segment);
        }
    }
    return gone;
}

const char* entry_noun(int count) { return count == 1 ? "entry" : "entries"; }
const char* copy_noun(int count) { return count == 1 ? "copy" : "copies"; }

Plan build_plan(const std::vector<audit::Path_Entry>& entries, const String_List& user, const String_List& system,
                bool admin) {
    Plan plan;
    plan.admin = admin;
    plan.user_redundant = find_redundant(user, system);
    plan.user_duplicates = find_duplicates(user);
    plan.system_duplicates = find_duplicates(system);

    String_List user_keys = segment_keys(user);
    String_List system_keys = segment_keys(system);
    for (const audit::Path_Entry& entry : entries) {
        if (!audit::is_dead(entry.state)) continue;
        plan.dead.push_back(entry);
        std::string key = entry_key(entry);
        if (contains(user_keys, key)) {
            plan.user_dead.push_back(entry);
        } else if (contains(system_keys, key)) {
            plan.system_dead.push_back(entry);
        } else {
            plan.shell_dead.push_back(entry);
        }
    }
    return plan;
}

bool any_issue(const Plan& plan) {
    return !plan.dead.empty() || !plan.user_redundant.empty() || !plan.user_duplicates.empty() ||
           !plan.system_duplicates.empty();
}

bool any_actionable(const Plan& plan) {
    if (!plan.user_dead.empty() || !plan.user_redundant.empty() || !plan.user_duplicates.empty()) return true;
    return plan.admin && (!plan.system_dead.empty() || !plan.system_duplicates.empty());
}

Registry_Paths apply(const Registry_Paths& paths, bool admin, const Selection& selection) {
    Registry_Paths result;
    result.user = without(paths.user, selection.user_dead);
    result.system = admin ? without(paths.system, selection.system_dead) : paths.system;

    // Looked up again, since System may have just lost the other copy.
    String_List remove;
    for (const std::string& key : segment_keys(find_redundant(result.user, result.system))) {
        if (contains(selection.user_redundant, key)) remove.push_back(key);
    }
    result.user = without(result.user, remove);

    result.user = dedup(result.user, selection.user_duplicates);
    if (admin) result.system = dedup(result.system, selection.system_duplicates);
    return result;
}

} // namespace cleanplan
