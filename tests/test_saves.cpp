#include "console/console.hpp"
#include "console/match_store.hpp"
#include "console/profile_store.hpp"
#include "fixtures.hpp"

#include <fstream>
#include <random>
#include <sstream>

using namespace test;
using namespace codex::session;
namespace fs = std::filesystem;

namespace {
struct TempDirectory {
    fs::path path;
    TempDirectory()
    {
        std::random_device random;
        do {
            path = fs::temp_directory_path() / ("codex-saves-" + std::to_string(random()));
        } while (!fs::create_directory(path));
    }
    ~TempDirectory()
    {
        std::error_code ec;
        fs::remove_all(path, ec);
    }
};

void exercise(MatchStore& store)
{
    CHECK(store.list().names.empty());
    CHECK(!store.load("missing").found);
    CHECK(store.save("../x", "bad") == "invalid save name");
    CHECK(store.load("nul").error == "invalid save name");
    CHECK(store.remove("../x") == "invalid save name");
    CHECK(store.remove("missing") == "save not found");
    CHECK(store.save("temp", "data").empty());
    CHECK(store.remove("temp").empty());
    CHECK(!store.load("temp").found);
    CHECK(store.save("z", "first").empty());
    CHECK(store.save("z", "second").empty());
    CHECK(store.load("z").data == "second");
    const std::string bytes(5000, '\0');
    CHECK(store.save("a", bytes).empty());
    CHECK(store.load("a").data == bytes);
    CHECK(store.list().names == std::vector<std::string>({"a", "z"}));
}

struct ConsoleTest {
    achievements::MemoryProfileStore profile;
    MemoryMatchStore saves;

    std::string run(const std::string& script, int seed = 7)
    {
        std::istringstream in(script);
        std::ostringstream out;
        CHECK(runConsole(in, out, seed, profile, saves) == 0);
        return out.str();
    }
};

std::string placeCard(const Game& g)
{
    const auto id = g.activePlayer().hand().at(0);
    const auto pos = g.activePlayer().board().legalPositions(g.catalog(), id, back).at(0);
    return "p " + std::to_string(id) + " b " + std::to_string(pos.x) + " " + std::to_string(pos.y) + "\n";
}

const std::string solo = "standard\nP0\n\nb\n1\n";
const std::string local = "expansion chronicles\ntarget 6\nfinal-draw off\n2\nA\n\nB\n\nn\nb\nsave team\n";
}  // namespace

TEST(saves, names_and_repositories)
{
    for (auto name : {"a", "a-z_09", "com0", "lpt10"}) CHECK(isValidSaveName(name));
    for (auto name : {"", "A", "../x", "a/b", "a b", "con", "prn", "aux", "nul", "com1", "lpt9"})
        CHECK(!isValidSaveName(name));
    CHECK(isValidSaveName(std::string(40, 'x')));
    CHECK(!isValidSaveName(std::string(41, 'x')));
    MemoryMatchStore memory;
    exercise(memory);
    TempDirectory tmp;
    const auto dir = tmp.path / "saves";
    FileMatchStore files(dir);
    exercise(files);
    CHECK(!fs::exists(dir / "z.txt.tmp"));
    fs::create_directory(dir / "folder.txt");
    CHECK(!files.save("folder", "bad").empty());
    CHECK(!files.load("folder").error.empty());
    std::ofstream(dir / "bad name.txt") << "bad";
    std::ofstream(dir / "other.bin") << "bad";
    std::error_code ec;
    for (auto file : {"link.txt", "link.txt.tmp"}) {
        fs::create_symlink(dir / "z.txt", dir / file, ec);
        if (!ec) {
            if (dir / file == dir / "link.txt") {
                const auto link = files.load("link");
                CHECK(!link.found && !link.error.empty() && link.data.empty());
            }
            CHECK(!files.save("link", "bad").empty());
            CHECK(files.list().names.size() == 2);
            fs::remove(dir / file);
        }
    }
    fs::create_hard_link(dir / "z.txt", dir / "hard.txt.tmp", ec);
    if (!ec) CHECK(!files.save("hard", "bad").empty());
    CHECK(files.load("z").data == "second");
    CHECK(files.list().names == std::vector<std::string>({"a", "z"}));
    FileMatchStore invalid(dir / "z.txt");
    CHECK(!invalid.list().error.empty());
    CHECK(!invalid.save("x", "bad").empty());
}

TEST(saves, resume_and_replace)
{
    ConsoleTest app;
    CHECK(app.run(local + "saves\n").find("team | A, B | chronicles | 2p | step 1/1") != std::string::npos);
    const auto restored = app.run("load team\nundo\n");
    CHECK(restored.find("Rules: target 6 | final draw off | expansion Forest Chronicles") != std::string::npos);
    CHECK(restored.find("Undo/redo is disabled") != std::string::npos);
    CHECK(app.saves.save("broken", "bad").empty());
    const auto text = app.run(solo + "load missing\nload broken\nload team\nn\nsave\nload team\ny\nredo\n");
    CHECK(text.find("Save 'missing' not found") != std::string::npos);
    CHECK(text.find("Could not load match 'broken'") != std::string::npos);
    CHECK(text.find("Undo/redo is disabled") != std::string::npos);
    CHECK(app.run("saves\n").find("quicksave | P0 | standard (standard) | 1p | step 2/2") != std::string::npos);
}

TEST(saves, delete_confirmation)
{
    ConsoleTest app;
    app.run(solo + "save slot\ndelete slot\nn\n");
    CHECK(app.saves.load("slot").found);
    CHECK(app.run("delete slot\nyes\n").find("Deleted save 'slot'.") != std::string::npos);
    CHECK(!app.saves.load("slot").found);
}

TEST(saves, committed_progress)
{
    ConsoleTest app;
    Game g(players(1), 7);
    setup(g);
    const auto start = solo + placeCard(g);
    // Inspect the profile at the next prompt, before EOF triggers the exit flush.
    struct Probe : std::stringbuf {
        explicit Probe(ConsoleTest& owner) : app(owner) {}
        ConsoleTest& app;
        bool flushed = false;
        int sync() override
        {
            if (str().find("Saved match 'quicksave'") != std::string::npos)
                flushed = app.profile.load().data.find("cards_played=1\n") != std::string::npos;
            return 0;
        }
    } probe(app);
    std::ostream output(&probe);
    std::istringstream input(start + "save\n");
    CHECK(runConsole(input, output, 7, app.profile, app.saves) == 0);
    CHECK(probe.flushed);
    CHECK(app.profile.load().data.find("cards_played=1\n") != std::string::npos);
    CHECK(app.profile.save("cards_played=9\n").empty());
    const auto text = app.run(start + "save\nundo\nredo\nq\ny\n");
    const auto unlock = "Achievement Unlocked: Scribe I";
    CHECK(text.find(unlock) != std::string::npos);
    CHECK(text.find(unlock) == text.rfind(unlock));
    CHECK(text.find("Redid action") != std::string::npos);
    const auto resumed = app.run("load\n1\n");
    CHECK(resumed.find("drafted cards:") != std::string::npos);
    CHECK(resumed.find("starting resources:") == std::string::npos);
    CHECK(resumed.find("You drew") != std::string::npos);
    CHECK(resumed.find(unlock) == std::string::npos);
    CHECK(app.profile.load().data.find("cards_played=10\n") != std::string::npos);
}

TEST(saves, replay)
{
    ConsoleTest app;
    app.run(local);
    const auto before = app.profile.load();
    const std::string commands = "n\n\np\ng 1\nstart\nend\nboards\nlog\nstyle ascii\nstyle unicode\nstyle color\nq\n";
    for (const auto& script : {"replay team\n" + commands + "saves\n", solo + "replay\n" + commands + "save\n"}) {
        const auto text = app.run(script);
        for (auto part : {"Replay: ", "Step 0/", "Action #1", "Visible symbols", "Style: ascii",
                          "Style: unicode", "Style: color", "> "})
            CHECK(text.find(part) != std::string::npos);
        const bool menu = text.find("Replay: team") != std::string::npos;
        std::size_t pos = 0;
        for (int step : menu ? std::vector<int>{0, 1, 0, 1, 0, 1} : std::vector<int>{0, 1, 2, 1, 1, 0, 2}) {
            pos = text.find(" | Step " + std::to_string(step) + "/", pos);
            CHECK(pos != std::string::npos);
            ++pos;
        }
        CHECK(text.find(menu ? "> 1. " : "> 2. ", pos) != std::string::npos);
        CHECK(text.find(menu ? "Saved matches" : "Saved match 'quicksave'", pos) != std::string::npos);
        CHECK(app.profile.load().found == before.found);
        CHECK(app.profile.load().data == before.data);
    }
}

TEST(saves, finished)
{
    ConsoleTest app;
    RuleConfig rules;
    rules.triggerScore = 1;
    Game g(players(1), 7, rules);
    setup(g);
    std::string script = "target 1\n" + solo;
    while (g.phase() != Phase::Finished) {
        if (g.phase() == Phase::Place) script += placeCard(g);
        if (g.phase() == Phase::Draw) script += std::to_string(static_cast<int>(available(g)) + 1) + "\n";
        advance(g);
    }
    app.run(script + "save done\nq\n");
    const auto text = app.run("load done\n");
    CHECK(text.find("Final scores") != std::string::npos);
    CHECK(text.find("already finished. Use replay done") != std::string::npos);
}

TEST(saves, early_branch_win)
{
    ConsoleTest app;
    Game g(players(1), 0, {1, false, RivalDifficulty::Easy});
    setup(g);
    std::string script = "target 1\nfinal-draw off\neasy\nP0\n\nb\n1\n";
    const auto draw = std::to_string(static_cast<int>(DrawSource::ResourceDeck) + 1) + "\n";
    for (int i = 0; i < 2; ++i) {
        script += placeCard(g) + draw;
        playCard(g);
        CHECK(g.draw(0, DrawSource::ResourceDeck));
        CHECK(g.playRival());
    }
    script += "undo\nundo\nundo\nundo\n";
    Game branch(players(1), 0, {1, false, RivalDifficulty::Easy});
    setup(branch);
    const auto& player = branch.activePlayer();
    const auto id = player.hand().front();
    const auto pos = player.board().legalPositions(branch.catalog(), id, front).at(0);
    script += "p " + std::to_string(id) + " f " + std::to_string(pos.x) + " " + std::to_string(pos.y) + "\n" + draw;
    playCard(branch, front);
    CHECK(branch.draw(0, DrawSource::ResourceDeck));
    CHECK(branch.playRival());
    const auto text = app.run(script + placeCard(branch) + "q\n", 0);
    CHECK(text.find("By a Hair") != std::string::npos);
    const auto data = app.profile.load().data;
    for (auto stat : {"games_completed=1\n", "games_won=1\n", "tybor_wins_easy=1\n", "cards_played=2\n"})
        CHECK(data.find(stat) != std::string::npos);
}

TEST(saves, catalog_version_checks)
{
    ConsoleTest app;
    app.run(solo + "save original\n");
    const auto original = app.saves.load("original").data;
    auto changed = original;
    const std::string key = "catalog_fingerprint=";
    changed.replace(changed.find(key) + key.size(), 16, "0000000000000000");
    CHECK(app.saves.save("legacy", "version=1\n" + original.substr(original.find("expansion="))).empty());
    CHECK(app.saves.save("changed", changed).empty());
    const auto output = app.run(solo + "load legacy\nsave first\nload changed\nsave second\n");
    CHECK(output.find("Could not load match 'legacy'") != output.npos);
    CHECK(output.find("Incompatible legacy save format") != output.npos);
    CHECK(output.find("Could not load match 'changed'") != output.npos);
    CHECK(output.find("Incompatible catalog fingerprint") != output.npos);
    CHECK(app.saves.load("first").data == original);
    CHECK(app.saves.load("second").data == original);
}
