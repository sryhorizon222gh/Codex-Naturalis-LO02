#include "console/console.hpp"

#include <exception>
#include <iostream>
#include <random>
#include <string>

#ifdef _WIN32
#include "lan/lan.hpp"

#include <charconv>
#include <optional>
#include <string_view>
#endif

namespace {

#ifdef _WIN32
std::optional<int> number(std::string_view text, int min, int max)
{
    int value = 0;
    const auto end = text.data() + text.size();
    const auto [tail, error] = std::from_chars(text.data(), end, value);
    if (error == std::errc{} && tail == end && value >= min && value <= max) {
        return value;
    }
    return std::nullopt;
}
#endif

void usage(std::ostream& output)
{
    output << "Usage:\n  canopy_transects [--quick] [--atlas]                 Local play (default: classic)\n";
#ifdef _WIN32
    output << "  canopy_transects --server PLAYERS [PORT] [--quick] [--atlas]  Host a LAN game (2-4 players)\n"
           << "  canopy_transects --join IPV4 [PORT]      Join a LAN game\n"
           << "  Default TCP port: " << canopy::lan::defaultPort << '\n';
#endif
}

}  // namespace

int main(int argc, char** argv)
{
    try {
        bool quick = false, atlas = false;
        while (argc > 1) {
            const std::string flag(argv[argc - 1]);
            if (!quick && flag == "--quick") quick = true;
            else if (!atlas && flag == "--atlas") atlas = true;
            else break;
            --argc;
        }
        auto rules = quick ? canopy::RuleConfig::quick() : canopy::RuleConfig::classic();
        rules.atlas = atlas;
        if (argc == 1) {
            return canopy::runConsole(std::cin, std::cout, std::random_device{}(), rules);
        }
        if (!quick && !atlas && argc == 2 && std::string(argv[1]) == "--help") {
            usage(std::cout);
            return 0;
        }
#ifdef _WIN32
        if (argc == 3 || argc == 4) {
            const std::string_view mode(argv[1]);
            const auto port = argc == 4 ? number(argv[3], mode == "--server" ? 0 : 1, 65535)
                                        : std::optional{canopy::lan::defaultPort};
            if (port && mode == "--server") {
                if (const auto players = number(argv[2], 2, 4)) {
                    return canopy::runLanServer(*players, *port, rules);
                }
            }
            if (!quick && !atlas && port && mode == "--join") {
                return canopy::runLanClient(argv[2], *port);
            }
        }
#endif
        usage(std::cerr);
        return 2;
    } catch (const std::exception& failure) {
        std::cerr << "Unable to run Canopy Transects: " << failure.what() << '\n';
        return 1;
    }
}
