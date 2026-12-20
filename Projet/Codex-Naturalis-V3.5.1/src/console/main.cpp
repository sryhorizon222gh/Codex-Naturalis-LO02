#if defined(_MSC_VER) && !defined(_CRT_SECURE_NO_WARNINGS)
// Use the standard getenv interface on every platform.
#define _CRT_SECURE_NO_WARNINGS
#endif

#include "ai/controller.hpp"
#include "console/profile_store.hpp"
#include "console/match_store.hpp"
#include <memory>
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
#ifdef ENABLE_VIRTUAL_TERMINAL_PROCESSING
        color = GetConsoleMode(output, &mode) &&
                SetConsoleMode(output, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
#endif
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
    out << "Usage: codex_naturalis [--style color|unicode|ascii] [--seed uint32] [--profile path] [--saves-dir dir]"
           " [--benchmark N] [--target-score N] [--no-final-draw] [--expansion standard|chronicles] [--no-save] [--help|-h]\n";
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
        std::filesystem::path path, savesDir;
        codex::ConsoleConfig config;
        bool noSave = false;
        std::optional<int> benchmarkGames;
        bool help = false;
        for (int i = 1; i < argc; ++i) {
            const std::string_view arg = argv[i];
            if (arg == "--help" || arg == "-h") {
                help = true;
            } else if (arg == "--no-save") {
                noSave = true;
            } else if (arg == "--no-final-draw") {
                config.rules.drawOnFinalRound = false;
            } else if (arg == "--benchmark" && i + 1 < argc) {
                const std::string_view value = argv[++i];
                const auto end = value.data() + value.size();
                auto [tail, error] = std::from_chars(value.data(), end, benchmarkGames.emplace());
                if (error != std::errc{} || tail != end || *benchmarkGames < 1 || *benchmarkGames > 10000)
                    return usage(std::cerr, 2);
            } else if (arg == "--target-score" && i + 1 < argc) {
                const std::string_view value = argv[++i];
                const auto end = value.data() + value.size();
                auto [tail, error] = std::from_chars(value.data(), end, config.rules.triggerScore);
                if (error != std::errc{} || tail != end || config.rules.triggerScore < 1)
                    return usage(std::cerr, 2);
            } else if (arg == "--expansion" && i + 1 < argc) {
                const auto expansion = codex::expansions::expansionFrom(argv[++i]);
                if (!expansion) return usage(std::cerr, 2);
                config.expansion = *expansion;
            } else if ((arg == "--profile" || arg == "--saves-dir") && i + 1 < argc) {
                const std::string_view value = argv[++i];
                if (value.empty() || value.substr(0, 2) == "--") return usage(std::cerr, 2);
                (arg == "--profile" ? path : savesDir) = value;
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
        if (benchmarkGames) {
            const auto result = codex::ai::runBenchmark(*benchmarkGames, initialSeed, config.expansion, config.rules);
            codex::ai::printBenchmark(std::cout, result);
            return 0;
        }
        using namespace codex::achievements;
        using namespace codex::session;
        std::unique_ptr<ProfileStore> profileStore;
        std::unique_ptr<MatchStore> matchStore;
        if (!noSave) {
            if (path.empty()) path = defaultProfile();
            if (!path.empty()) {
                profileStore = std::make_unique<FileProfileStore>(path);
                if (savesDir.empty()) savesDir = path.parent_path() / "saves";
            } else std::cerr << "Warning: no profile directory available. Using in-memory achievements.\n";
            if (!savesDir.empty()) matchStore = std::make_unique<FileMatchStore>(savesDir);
            else std::cerr << "Warning: no saves directory available. Using in-memory saves.\n";
        }
        if (!profileStore) profileStore = std::make_unique<MemoryProfileStore>();
        if (!matchStore) matchStore = std::make_unique<MemoryMatchStore>();
        return codex::runConsole(std::cin, std::cout, initialSeed, *profileStore, *matchStore, config);
    } catch (const std::exception& failure) {
        std::cerr << "Unable to run Codex Naturalis: " << failure.what() << '\n';
        return 1;
    }
}
