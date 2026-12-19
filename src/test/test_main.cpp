// Runs every TEST in the *_test.cpp files. Exits with 1 if any failed (ctest reads this).
//   ph_test           all tests
//   ph_test <name>    the tests whose names contain <name>

#include "core/platform.h"
#include "test/test.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

#ifdef _WIN32
#include <direct.h>
#include <process.h>
#else
#include <sys/stat.h>
#include <unistd.h>
#endif

struct Test_Case {
    const char* name;
    Test_Proc proc;
};

static const int MAX_TESTS = 256;
static Test_Case tests[MAX_TESTS];
static int test_count;
static int failures;

int register_test(const char* name, Test_Proc proc) {
    if (test_count == MAX_TESTS) {
        fprintf(stderr, "Too many tests: raise MAX_TESTS.\n");
        exit(1);
    }
    tests[test_count++] = {name, proc};
    return test_count;
}

void test_fail(const char* file, int line, const char* what) {
    fprintf(stderr, "  %s(%d): CHECK(%s) failed\n", file, line, what);
    failures++;
}

void check_equal(const char* file, int line, const std::string& got, const std::string& want) {
    if (got != want) test_fail(file, line, ("\"" + got + "\" == \"" + want + "\"").c_str());
}

// ---------------------------------------------------------------------------- temp files

void make_dir(const std::string& path) {
#ifdef _WIN32
    int result = _mkdir(path.c_str());
#else
    int result = mkdir(path.c_str(), 0755);
#endif
    if (result != 0) test_fail(__FILE__, __LINE__, ("make_dir " + path).c_str());
}

std::string make_temp_dir() {
    static int count = 0;
    std::string base = "/tmp";
    platform::get_env(ON_WINDOWS ? "TEMP" : "TMPDIR", &base);
#ifdef _WIN32
    int pid = _getpid();
#else
    int pid = getpid();
#endif
    std::string path = str_fmt("%s%cph-test-%d-%d", base.c_str(), ON_WINDOWS ? '\\' : '/', pid, count++);
    make_dir(path);
    return path;
}

void write_file(const std::string& path, const std::string& data) {
    FILE* file = fopen(path.c_str(), "wb");
    if (!file) {
        test_fail(__FILE__, __LINE__, ("write_file " + path).c_str());
        return;
    }
    fwrite(data.data(), 1, data.size(), file);
    fclose(file);
}

void make_link(const std::string& target, const std::string& link) {
#ifdef _WIN32
    int result = system(("mklink /J \"" + link + "\" \"" + target + "\" >NUL").c_str());
#else
    int result = symlink(target.c_str(), link.c_str());
#endif
    if (result != 0) test_fail(__FILE__, __LINE__, ("make_link " + link).c_str());
}

void delete_path(const std::string& path) {
#ifdef _WIN32
    if (_rmdir(path.c_str()) == 0) return; // remove() only deletes files on Windows
#endif
    if (remove(path.c_str()) != 0) test_fail(__FILE__, __LINE__, ("delete_path " + path).c_str());
}

// ---------------------------------------------------------------------------- main

int main(int argc, char** argv) {
    const char* filter = argc > 1 ? argv[1] : nullptr;
    int ran = 0, failed_tests = 0;
    for (int i = 0; i < test_count; i++) {
        if (filter && !strstr(tests[i].name, filter)) continue;
        int before = failures;
        tests[i].proc();
        ran++;
        if (failures > before) {
            failed_tests++;
            fprintf(stderr, "FAILED %s\n", tests[i].name);
        }
    }
    if (failed_tests > 0) {
        printf("%d of %d tests failed.\n", failed_tests, ran);
    } else {
        printf("Finished %d tests. All tests were successful.\n", ran);
    }
    return failed_tests > 0 ? 1 : 0;
}
