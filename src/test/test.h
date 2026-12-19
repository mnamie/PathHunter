// A minimal unit test runner. A test is a function declared with TEST(name) in a *_test.cpp file:
//
//   TEST(adds_numbers) {
//       CHECK(1 + 1 == 2);
//   }
//
// test_main.cpp runs them all, one after another, and reports the failures. A failed CHECK prints
// where it was and the test carries on.
#pragma once

#include <string>

typedef void (*Test_Proc)();

// Adds a test to the list. Returns an unused value, so that registering can be the value of a
// file-level static.
int register_test(const char* name, Test_Proc proc);
// Records a failure in the running test.
void test_fail(const char* file, int line, const char* what);
void check_equal(const char* file, int line, const std::string& got, const std::string& want);

#define TEST(name)                                                  \
    static void test_##name();                                      \
    static int test_reg_##name = register_test(#name, test_##name); \
    static void test_##name()

#define CHECK(expr)                                        \
    do {                                                   \
        if (!(expr)) test_fail(__FILE__, __LINE__, #expr); \
    } while (0)

// For strings: prints both when they differ.
#define CHECK_EQ(got, want) check_equal(__FILE__, __LINE__, got, want)

// ---------------------------------------------------------------------------- temp files

// Makes a new, empty directory and returns its path.
std::string make_temp_dir();
void make_dir(const std::string& path);
void write_file(const std::string& path, const std::string& data);
// `target` can be relative to the link. On Windows this makes a junction, so it has to be absolute.
void make_link(const std::string& target, const std::string& link);
// Deletes a file, a link or an empty directory. Delete what's inside a directory first.
void delete_path(const std::string& path);
