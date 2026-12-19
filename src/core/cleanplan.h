// What cleaning can remove from the registry PATH values, for `ph clean` and the GUI. Nothing here
// reads or writes the registry: it only works on lists of segments.
//
// Segments are compared by key: variables expanded, no trailing separator, lowercase.
#pragma once

#include "core/audit.h"

namespace cleanplan {

// The key of a raw registry segment.
std::string segment_key(const std::string& segment);
// The key of a PATH entry, whose variables are already expanded.
std::string entry_key(const audit::Path_Entry& entry);
String_List segment_keys(const String_List& segments);
String_List entry_keys(const std::vector<audit::Path_Entry>& entries);

struct Duplicate {
    std::string key;
    std::string display; // the first occurrence, expanded
    int extra;           // copies after the first
};

// The segments that appear more than once, in order of first appearance.
std::vector<Duplicate> find_duplicates(const String_List& segments);
int total_extra(const std::vector<Duplicate>& duplicates);
// The User segments that System has too.
String_List find_redundant(const String_List& user, const String_List& system);

// Without the segments whose key is in `keys`.
String_List without(const String_List& segments, const String_List& keys);
// Keeps only the first of each segment.
String_List dedup(const String_List& segments);
// The same, but only for the segments whose key is in `keys`.
String_List dedup(const String_List& segments, const String_List& keys);
// The segments of `before` that aren't in `after`, which is `before` with some removed.
String_List removed(const String_List& before, const String_List& after);

// "entry" or "entries", "copy" or "copies".
const char* entry_noun(int count);
const char* copy_noun(int count);

// Everything there is to clean.
struct Plan {
    bool admin = false;
    std::vector<audit::Path_Entry> dead; // all of them; the next three split these up
    std::vector<audit::Path_Entry> user_dead;
    std::vector<audit::Path_Entry> system_dead;
    std::vector<audit::Path_Entry> shell_dead; // in neither registry value: a shell or launcher added it
    String_List user_redundant;                // raw User segments that System has too
    std::vector<Duplicate> user_duplicates;
    std::vector<Duplicate> system_duplicates;
};

Plan build_plan(const std::vector<audit::Path_Entry>& entries, const String_List& user, const String_List& system,
                bool admin);
// Whether there's anything to report.
bool any_issue(const Plan& plan);
// Whether any of it can be removed with the rights we have.
bool any_actionable(const Plan& plan);

// The parts of a plan to remove, as lists of keys.
struct Selection {
    String_List user_dead;
    String_List system_dead;
    String_List user_redundant;
    String_List user_duplicates;
    String_List system_duplicates;
};

struct Registry_Paths {
    String_List user;
    String_List system;
};

// The registry values after removing the selection, in the order `ph clean` does it: dead, then
// redundant, then duplicates. System only changes if `admin`.
Registry_Paths apply(const Registry_Paths& paths, bool admin, const Selection& selection);

} // namespace cleanplan
