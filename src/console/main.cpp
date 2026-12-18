#include "console/console.hpp"
#include "console/display.hpp"
#include "lan/lan.hpp"

#include <charconv>
#include <cstdio>
#include <exception>
#include <iostream>
#include <optional>
#include <random>
#include <string>
#include <string_view>

#ifdef _WIN32
#include <io.h>
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace {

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

void initTerminal()
{
#ifdef _WIN32
    if (_isatty(_fileno(stdout))) {
        SetConsoleOutputCP(CP_UTF8);
        SetConsoleCP(CP_UTF8);
        HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
        DWORD mode = 0;
        if (GetConsoleMode(out, &mode)) {
            SetConsoleMode(out, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
        }
        canopy::display::currentStyle() = canopy::display::Style::Color;
    }
#else
    if (isatty(STDOUT_FILENO)) {
        canopy::display::currentStyle() = canopy::display::Style::Color;
    }
#endif
}

void usage(std::ostream& output)
{
    output << "Usage:\n"
           << "  canopy_transects [--style color|unicode|ascii]   Local play (Base 102)\n"
           << "  canopy_transects --hub [PORT]                    Host V2.0 multi-room lobby\n"
           << "  canopy_transects --hub-join HOST [PORT]          Join V2.0 multi-room lobby (TUI)\n"
           << "  canopy_transects --server PLAYERS [PORT]         Single-room LAN host (Base 102)\n"
           << "  canopy_transects --join IPV4 [PORT]              Single-room LAN join\n"
           << "  Default ports: hub=" << canopy::lan::defaultHubPort << ", legacy=" << canopy::lan::defaultPort << '\n';
}

}  // namespace

int main(int argc, char** argv)
{
    try {
        initTerminal();
        while (argc > 1) {
            const std::string flag(argv[argc - 1]);
            if (argc > 2 && std::string(argv[argc - 2]) == "--style" && canopy::display::setStyleByName(flag)) {
                --argc;
            }
            else break;
            --argc;
        }
        const auto rules = canopy::RuleConfig::foundation();
        if (argc == 1) {
            return canopy::runConsole(std::cin, std::cout, std::random_device{}(), rules);
        }
        if (argc == 2 && std::string(argv[1]) == "--help") {
            usage(std::cout);
            return 0;
        }
        if ((argc == 2 || argc == 3) && std::string_view(argv[1]) == "--hub") {
            const auto port = argc == 3 ? number(argv[2], 0, 65535) : std::optional{canopy::lan::defaultHubPort};
            if (port) return canopy::runHubServer(*port);
        }
        if ((argc == 3 || argc == 4) && std::string_view(argv[1]) == "--hub-join") {
            const auto port = argc == 4 ? number(argv[3], 1, 65535) : std::optional{canopy::lan::defaultHubPort};
            if (port) return canopy::runHubClient(argv[2], *port);
        }
        if (argc == 3 || argc == 4) {
            const std::string_view mode(argv[1]);
            const auto port = argc == 4 ? number(argv[3], mode == "--server" ? 0 : 1, 65535)
                                        : std::optional{canopy::lan::defaultPort};
            if (port && mode == "--server") {
                if (const auto players = number(argv[2], 2, 4)) {
                    return canopy::runLanServer(*players, *port, rules);
                }
            }
            if (port && mode == "--join") {
                return canopy::runLanClient(argv[2], *port);
            }
        }
        usage(std::cerr);
        return 2;
    } catch (const std::exception& failure) {
        std::cerr << "Unable to run Codex Naturalis: " << failure.what() << '\n';
        return 1;
    }
}
