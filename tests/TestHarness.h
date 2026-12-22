#pragma once
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

/** Deliberately tiny: the project takes no third-party test dependency. */
namespace test
{
struct Case { std::string name; std::function<void()> body; };
inline std::vector<Case>& cases() { static std::vector<Case> c; return c; }
inline int& failures() { static int f = 0; return f; }
struct Register { Register (const char* n, std::function<void()> b) { cases().push_back ({ n, std::move (b) }); } };

inline int runAll()
{
    for (auto& c : cases())
    {
        const int before = failures();
        c.body();
        std::printf ("[%s] %s\n", failures() == before ? "pass" : "FAIL", c.name.c_str());
    }
    std::printf ("%zu cases, %d failed checks\n", cases().size(), failures());
    return failures() == 0 ? 0 : 1;
}
}

#define TEST_JOIN2(a, b) a##b
#define TEST_JOIN(a, b) TEST_JOIN2 (a, b)
#define TEST(name) \
    static void TEST_JOIN (body, __LINE__)(); \
    static test::Register TEST_JOIN (reg, __LINE__) (name, TEST_JOIN (body, __LINE__)); \
    static void TEST_JOIN (body, __LINE__)()

#define CHECK(cond, ...) \
    do { if (! (cond)) { ++test::failures(); std::printf ("  %s:%d  %s  ", __FILE__, __LINE__, #cond); \
                         std::printf (__VA_ARGS__); std::printf ("\n"); } } while (false)
