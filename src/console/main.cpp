#include "console/console.hpp"

#include <exception>
#include <iostream>
#include <random>

int main()
{
    try {
        return canopy::runConsole(std::cin, std::cout, std::random_device{}());
    } catch (const std::exception& failure) {
        std::cerr << "Unable to run Canopy Transects: " << failure.what() << '\n';
        return 1;
    }
}
