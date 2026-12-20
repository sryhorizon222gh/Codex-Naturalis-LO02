#include "test_harness.hpp"

#include <iostream>

int main(int argc, char** argv)
{
    if (argc > 2) return 2;
    int ran = 0, failed = 0;
    for (const auto& item : test::cases()) {
        if (argc == 2 && item.group != argv[1]) continue;
        ++ran;
        try {
            item.run();
            continue;
        } catch (const test::Failure& e) {
            std::cerr << e.what();
        } catch (const std::exception& e) {
            std::cerr << item.file << ':' << item.line << ": " << e.what();
        } catch (...) {
            std::cerr << item.file << ':' << item.line << ": unknown exception";
        }
        std::cerr << " (" << item.group << '/' << item.name << ")\n";
        ++failed;
    }
    if (!ran) {
        std::cerr << "Unknown or empty test group\n";
        return 2;
    }
    std::cout << ran << " tests, " << failed << " failures\n";
    return failed ? 1 : 0;
}
