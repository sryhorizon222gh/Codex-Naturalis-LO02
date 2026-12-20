#pragma once

#include <stdexcept>
#include <string>
#include <vector>

namespace test {

struct Case {
    std::string group, name, file;
    int line;
    void (*run)();
};

inline std::vector<Case>& cases()
{
    static std::vector<Case> all;
    return all;
}

struct Failure : std::runtime_error {
    using std::runtime_error::runtime_error;
};

}  // namespace test

#define TEST(group, name) \
    static void name(); \
    static const auto name##_registered = \
        (test::cases().push_back({#group, #name, __FILE__, __LINE__, name}), true); \
    static void name()

#define CHECK(...) do { \
    if (!(__VA_ARGS__)) throw test::Failure(std::string(__FILE__) + ":" + \
        std::to_string(__LINE__) + ": " #__VA_ARGS__); \
} while (false)

#define THROWS(type, ...) do { \
    bool caught = false; \
    try { (void)(__VA_ARGS__); } catch (const type&) { caught = true; } \
    CHECK(caught && "Expected " #type " from " #__VA_ARGS__); \
} while (false)
