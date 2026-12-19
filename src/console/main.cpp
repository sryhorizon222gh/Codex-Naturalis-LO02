#if defined(_MSC_VER) && !defined(_CRT_SECURE_NO_WARNINGS)
// Use the standard getenv interface on every platform.
#define _CRT_SECURE_NO_WARNINGS
#endif

#include "console/profile_store.hpp"
#include "console/console.hpp"
#include "console/display.hpp"

#include <charconv>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <optional>
#include <random>
#include <string_view>

#ifdef _WIN32
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#elif defined(__unix__) || defined(__APPLE__)
#include <unistd.h>
#endif

namespace {

struct Terminal {
#ifdef _WIN32
    HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
    UINT inputCP = GetConsoleCP();
    UINT outputCP = GetConsoleOutputCP();
    DWORD mode = 0;
    bool color = false;

    Terminal()
    {
        if (inputCP) SetConsoleCP(CP_UTF8);
        if (outputCP) SetConsoleOutputCP(CP_UTF8);
        color = GetConsoleMode(output, &mode) &&
                SetConsoleMode(output, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
    }

    ~Terminal()
    {
        if (color) SetConsoleMode(output, mode);
        if (inputCP) SetConsoleCP(inputCP);
        if (outputCP) SetConsoleOutputCP(outputCP);
    }
#elif defined(__unix__) || defined(__APPLE__)
    bool color = isatty(STDOUT_FILENO) != 0;
#else
    bool color = false;
#endif
};

std::filesystem::path defaultProfile()
{
    using std::filesystem::path;
#ifdef _WIN32
    const auto base = std::getenv("APPDATA");
    if (base && *base) return path(base) / "CodexNaturalis/achievements.txt";
#elif defined(__APPLE__)
    const auto home = std::getenv("HOME");
    if (home && *home) return path(home) / "Library/Application Support/CodexNaturalis/achievements.txt";
#else
    const auto data = std::getenv("XDG_DATA_HOME");
    if (data && *data) return path(data) / "codex-naturalis/achievements.txt";
    const auto home = std::getenv("HOME");
    if (home && *home) return path(home) / ".local/share/codex-naturalis/achievements.txt";
#endif
    return {};
}

int usage(std::ostream& out, int code)
{
    out << "Usage: codex_naturalis [--style color|unicode|ascii] [--seed uint32] [--profile path] [--no-save] [--help|-h]\n";
    return code;
}

}  // namespace

int main(int argc, char** argv)
{
    using namespace codex::display;
    try {
        Terminal terminal;
        const char* term = std::getenv("TERM");
        const char* noColor = std::getenv("NO_COLOR");
        if (term && std::string_view(term) == "dumb") currentStyle() = Style::Ascii;
        else if (noColor && *noColor) currentStyle() = Style::Unicode;
        else if (terminal.color) currentStyle() = Style::Color;

        std::optional<std::uint32_t> seed;
        std::filesystem::path path;
        bool noSave = false;
        bool help = false;
        for (int i = 1; i < argc; ++i) {
            const std::string_view arg = argv[i];
            if (arg == "--help" || arg == "-h") {
                help = true;
            } else if (arg == "--no-save") {
                noSave = true;
            } else if (arg == "--profile" && i + 1 < argc) {
                path = argv[++i];
                if (path.empty()) return usage(std::cerr, 2);
            } else if (arg == "--style" && i + 1 < argc) {
                if (!setStyleByName(argv[++i])) return usage(std::cerr, 2);
            } else if (arg == "--seed" && i + 1 < argc) {
                const std::string_view value = argv[++i];
                const auto end = value.data() + value.size();
                auto [tail, error] = std::from_chars(value.data(), end, seed.emplace());
                if (error != std::errc{} || tail != end) return usage(std::cerr, 2);
            } else {
                return usage(std::cerr, 2);
            }
        }
        if (help) return usage(std::cout, 0);
        const auto initialSeed = seed ? *seed : std::random_device{}();
        if (!noSave) {
            if (path.empty()) path = defaultProfile();
            if (!path.empty()) {
                codex::achievements::FileProfileStore store(path);
                return codex::runConsole(std::cin, std::cout, initialSeed, store);
            }
            std::cerr << "Warning: no profile directory available. Using in-memory achievements.\n";
        }
        return codex::runConsole(std::cin, std::cout, initialSeed);
    } catch (const std::exception& failure) {
        std::cerr << "Unable to run Codex Naturalis: " << failure.what() << '\n';
        return 1;
    }
}
