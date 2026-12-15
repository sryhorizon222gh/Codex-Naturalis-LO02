#include "test.hpp"

#include <exception>
#include <iostream>
#include <string_view>
#include <utility>

int main(int argc, char* argv[])
{
    const std::pair<std::string_view, void (*)()> groups[]{
        {"board", boardTests}, {"scoring", scoringTests}, {"market", marketTests},
        {"multiplayer", multiplayerTests}, {"tybor", tyborTests}, {"revision", revisionTests}, {"solo", soloTests}, {"console", consoleTests}
    };

    try {
        for (const auto& [name, tests] : groups) {
            if (argc == 1 || name == argv[1]) {
                tests();
                std::cout << name << " passed\n";
                if (argc > 1) {
                    return 0;
                }
            }
        }
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
        return 1;
    }
    if (argc > 1) {
        std::cerr << "Unknown test group\n";
        return 2;
    }
    return 0;
}
