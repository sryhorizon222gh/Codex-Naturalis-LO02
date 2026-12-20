#include "console/match_store.hpp"
#include "achievements/profile.hpp"
#include "console/display.hpp"
#include "expansions/expansion.hpp"
#include "console/profile_store.hpp"
#include "fixtures.hpp"
#include "console/console.hpp"

#include <sstream>

using namespace test;

namespace {
std::string run(const std::string& script, int seed = 7, RuleConfig rules = {})
{
    std::istringstream in(script);
    std::ostringstream out;
    CHECK(runConsole(in, out, seed, rules) == 0);
    return out.str();
}

void ordered(const std::string& output, std::initializer_list<std::string> parts,
             const char* file, int line)
{
    std::size_t pos = 0;
    for (const auto& part : parts) {
        pos = output.find(part, pos);
        if (pos == std::string::npos)
            throw Failure(std::string(file) + ":" + std::to_string(line) + ": missing " + part);
        pos += part.size();
    }
}
#define EXPECT_TEXT(output, ...) ordered(output, {__VA_ARGS__}, __FILE__, __LINE__)

const std::string opening = "standard\nP0\n\nb\n1\n";

std::string direct(const Game& g)
{
    int id = g.activePlayer().hand().at(0);
    auto p = g.activePlayer().board().legalPositions(g.catalog(), id, back).at(0);
    return "p " + std::to_string(id) + " b " + std::to_string(p.x) + " " + std::to_string(p.y) + "\n";
}
}  // namespace

TEST(console, menu_and_difficulty)
{
    EXPECT_TEXT(run("invalid\nhelp\nstyle   ascii\nstyle unicode\nstyle color\nq\n"),
                "Enter a player count", "List legal spots", "Style: ascii", "Style: unicode", "Style: color");
    for (auto command : {"/cancel", "/quit", "menu"})
        EXPECT_TEXT(run(std::string("1\n") + command + "\nq\n"), "Tybor difficulty [easy/standard/hard]", "Players [1-4]");
    CHECK(run("1\nbogus\nq\n").find("Invalid difficulty.") != std::string::npos);
    for (auto [input, label] : std::map<std::string,std::string>{
             {"1\n\n", "Standard"}, {"1\nEASY\n", "Easy"}, {"Hard\n", "Hard"},
             {"standard\n", "Standard"}, {"tybor\nHard\n", "Hard"}, {"TYBOR\n\n", "Standard"}})
        EXPECT_TEXT(run(input + "Q\n\nb\n1\n"), "Tybor difficulty: " + label,
                    "Market", "Front", " (center symbols)", "Back", " (4 kingdom corners)",
                    "Starter | Back", "Market", "Secret Objectives", "First player: Q (Red)");
}

TEST(console, names_and_colors)
{
    for (auto command : {"/quit", "/cancel"})
        EXPECT_TEXT(run(std::string("2\n") + command + "\n"), "Player 1 name", "Players [1-4]");
    EXPECT_TEXT(run("easy\n\n   \n" + std::string(61, 'a') + "\na\tb\nTybor\nq\nblue\nf\n1\n"),
                "Enter a name", "Enter a name", "Enter a name", "Enter a name",
                "Tybor is reserved", "First player: q (Blue)");
    const auto text = run("3\nAda\n3\naDA\nBob\ngreen\nblue\nCam\n\nn\nb\nb\nb\n\n");
    EXPECT_TEXT(text, "Duplicate name", "Invalid or already taken color", "Ada (Green) - choose starter",
                "Bob (Blue) - choose starter", "Cam (Red) - choose starter", "Public Objectives",
                "Opening Hand", "Secret Objectives");
    CHECK(text.find("Public Objectives") > text.find("Cam (Red) - choose starter"));
    CHECK(text.find("Secret Objectives") > text.find("Cam (Red) - choose starter"));
}

TEST(console, patterns)
{
    auto diagram = [](const Objective& goal) {
        std::ostringstream out;
        display::showPattern(out, goal.pattern(), display::Style::Ascii);
        return out.str();
    };
    CHECK(diagram(DiagonalObjective(1, Kingdom::Plant, false)) == "    P . .\n    . P .\n    . . P\n");
    CHECK(diagram(LShapedObjective(2, Kingdom::Plant, Kingdom::Animal, {1, 1})) == "    P .\n    P .\n    . A\n");
    CHECK(diagram(expansions::DiamondObjective(3, Kingdom::Plant)) == "    . P .\n    P . P\n    . P .\n");
    CHECK(diagram(SymbolCountObjective(4, Symbol::Plant, 3)).empty());
}

TEST(console, commands)
{
    Game g(players(1), 7);
    setup(g);
    const auto& hand = g.activePlayer().hand();
    const auto id = std::to_string(hand.at(0));
    const auto gold = std::to_string(hand.at(2));
    const auto placed = "Placed " + g.catalog().at(hand[0]).name();
    for (auto command : {"p #1", "p 1"}) {
        auto text = run(opening + "l " + gold + " f\nl " + id + " b\n" + command + "\n0\n1\n");
        EXPECT_TEXT(text, "Gold requirements not met. Missing |", "[1] (", "+0 pts, covers 1", placed,
                    "Market\n", "Draw [1-6]", "Choose a market source", "Market\n", "Draw [1-6]",
                    "You drew #" + std::to_string(g.market().visible(DrawSource::ResourceA).value()));
    }
    EXPECT_TEXT(run(opening + "boards\nshow\nredraw\nhelp\nrest\nmenu\nn\nq\nn\nmenu\ny\n"),
                "Place (", "Scores", "Visible symbols", "Board (", "Round 1", "Round 1",
                "List legal spots", "Rest is available only", "Return to main menu?", "Place (",
                "Quit game?", "Place (", "Return to main menu?", "Players [1-4]");
    const auto draw = run(opening + direct(g) + "boards\nshow\nhand\ngoals\n1\n");
    CHECK(draw.find("Choose a market source") == std::string::npos);
    EXPECT_TEXT(draw, "Placed ", "Visible symbols", "Draw [1-6]", "Scores", "Draw [1-6]", "Secret Objective",
                "You drew #", "Round 2", "Since last turn", "Tybor took ", "Tybor took ");
    CHECK(draw.find("Tybor took ") > draw.find("Since last turn"));
    CHECK(draw.find("You drew #") == draw.rfind("You drew #"));
    const auto quit = run(opening + "q\ny\nhelp\n");
    EXPECT_TEXT(quit, "Quit game?");
    CHECK(quit.find("List legal spots") == std::string::npos);
}

TEST(console, invalid_preview_clears_old_spots)
{
    for (auto request : {"l", "l 8", "l 8 f extra", "l 8 unknown", "l 74 f"}) {
        const auto text = run(std::string("easy\nA\n\nb\n1\nl 74 b\n") + request + "\np #2\n", 1);
        EXPECT_TEXT(text, "[2] (1, -1)", "No preview cached.");
        CHECK(text.find("Placed ") == text.npos);
    }
}

TEST(console, preview_symbol_changes)
{
    const auto text = run("easy\nA\n\nb\n1\nl 74 b\nhowto\np #2\n", 1);
    EXPECT_TEXT(text, "[1] (-1, -1) +0 pts, covers 1 | symbols unchanged",
                "[2] (1, -1) +0 pts, covers 1 | -1 Fungi +1 Insect",
                "Placed Insect Gold 74", "Visible symbols | Plant 1 | Animal 1 | Insect 2");
}

TEST(console, replay_hides_first_player_during_setup)
{
    const auto text = run("2\nA\n\nB\n\nn\nreplay\nboards\nq\nb\nb\n\n1\n\nreplay\nend\nboards\nq\n1\n\n", 1);
    EXPECT_TEXT(text, "Step 0/0", "Step 3/3", "First player: B", "B (Blue) [FIRST]");
    CHECK(text.find("[FIRST]") > text.find("First player: B"));
}

TEST(console, early_eof)
{
    EXPECT_TEXT(run(""), "Players [1-4]");
    EXPECT_TEXT(run("1\n"), "Tybor difficulty [easy/standard/hard]");
    EXPECT_TEXT(run("1\n\n"), "Player 1 name");
    EXPECT_TEXT(run("1\n\nA\n"), "Pawn color");
    EXPECT_TEXT(run("easy\nA\n\n"), "choose starter side");
    EXPECT_TEXT(run("easy\nA\n\nb\n"), "Choose secret objective [1/2]");
    EXPECT_TEXT(run(opening), "Place (");
    Game g(players(1), 7);
    setup(g);
    EXPECT_TEXT(run(opening + direct(g)), "Placed ", "Draw [1-6]");
}

TEST(console, complete_transcripts)
{
    for (int scenario = 0; scenario <= 4; ++scenario) {
        const bool tie = scenario == 0;
        const int n = tie ? 1 : scenario;
        // Find a natural solo tie without depending on a particular library's shuffle.
        RuleConfig rules{tie ? 1 : 20, true, RivalDifficulty::Easy};
        int seed = 0;
        if (tie) {
            for (; seed < 250; ++seed) {
                Game trial(players(1), seed, rules);
                setup(trial);
                finish(trial);
                if (trial.result()->decidedByTieBreaker) break;
            }
            CHECK(seed < 250);
        }
        Game g(players(n), seed, rules);
        std::ostringstream script;
        script << "style ascii\n" << n << '\n';
        if (n == 1) script << "easy\n";
        for (auto p : players(n)) script << p.name << "\n\n";
        if (n > 1) script << "n\n";
        for (int i = 0; i < n; ++i) script << "b\n";
        for (int i = 0; i < n; ++i) script << (n > 1 ? "\n1\n" : "1\n");
        setup(g);
        while (g.phase() != Phase::Finished) {
            if (g.phase() == Phase::Place) {
                if (n > 1) script << '\n';
                script << direct(g);
            } else if (g.phase() == Phase::Draw) {
                script << static_cast<int>(available(g))+1 << '\n';
                if (n > 1) script << '\n';
            }
            advance(g);
        }
        script << "replay\nq\nboards\nach\n";
        const auto text = run(script.str(), seed, rules);
        EXPECT_TEXT(text, "Replay: current match", "Press Enter for main menu", "Visible symbols", "Achievements (");
        if (n > 1) EXPECT_TEXT(text, "You drew #", "Press Enter to end turn > " +
                                std::string(60, '\n') + "Press Enter when ");
        else EXPECT_TEXT(text, "Tybor took ");
        if (tie) EXPECT_TEXT(text, "Tie-breaker: Tybor wins ties.");
        EXPECT_TEXT(text, "Final scores |", " | objective points ", "[Public]", "[Public]", "[Secret]");
        const auto& result = *g.result();
        for (const auto& row : result.rows) {
            std::ostringstream line;
            line << row.name;
            if (row.color) line << " (" << toString(*row.color) << ')';
            line << " | total " << row.total() << " | immediate " << row.immediateScore
                 << " | objective points " << row.objectivePoints() << '\n';
            EXPECT_TEXT(text, line.str());
        }
        std::string winners = result.sharedVictory ? "Tie" : "Winner";
        for (auto i : result.winners) winners += " | " + result.rows[i].name;
        EXPECT_TEXT(text, winners + "\n");
    }
}

TEST(console, achievements_across_sessions)
{
    achievements::MemoryProfileStore store;
    CHECK(store.save("cards_played=9\n").empty());
    auto session = [&](const std::string& script) {
        std::istringstream in(script);
        std::ostringstream out;
        CHECK(runConsole(in, out, 7, store) == 0);
        return out.str();
    };
    Game g(players(1), 7);
    setup(g);
    EXPECT_TEXT(session("style ascii\nach\n" + opening + direct(g) + "ach\n"),
                "Achievements (0/37 unlocked)", "[ ] Scribe I - Play 10 cards (9/10)",
                "[Milestones]", "[Hidden / Situational]", "[ ] ??? - Hidden achievement",
                "Placed ", "[*] Achievement Unlocked: Scribe I - Play 10 cards", "Draw [1-6]",
                "[x] Scribe I");
    EXPECT_TEXT(session("achievements\nq\n"), "Achievements (1/37 unlocked)",
                "[x] Scribe I - Play 10 cards (10/10)");
}

TEST(console, damaged_profile)
{
    using namespace achievements;
    for (auto bad : {"version=2", "bad", "unknown=1", "cards_played=-1", "version=1\nversion=1"})
        CHECK(!parseSnapshot(bad).error.empty());
    CHECK(parseSnapshot("cards_played=9\n").snapshot.stats.at(StatKey::CardsPlayed) == 9);
    MemoryProfileStore store;
    store.save("version=2\n");
    Game g(players(1), 7);
    setup(g);
    std::istringstream in(opening + direct(g) + "q\ny\n");
    std::ostringstream out;
    CHECK(runConsole(in, out, 7, store) == 0);
    EXPECT_TEXT(out.str(), "Warning: could not parse achievements", "Placed ");
    CHECK(store.load().data == "version=2\n");
}

TEST(console, unreadable_profile_never_overwritten)
{
    struct UnreadableStore final : achievements::ProfileStore {
        int writes = 0;
        achievements::LoadResult load() const override { return {{}, false, "read failed"}; }
        std::string save(std::string_view) override { ++writes; return {}; }
    } store;
    Game g(players(1), 7);
    setup(g);
    std::istringstream in(opening + direct(g) + "save\nmenu\ny\nq\n");
    std::ostringstream out;
    CHECK(runConsole(in, out, 7, store) == 0);
    CHECK(store.writes == 0);
    EXPECT_TEXT(out.str(), "could not load achievements (read failed)", "starting in memory", "Saved match");
}

TEST(console, achievement_store_warnings)
{
    struct BrokenStore final : achievements::ProfileStore {
        achievements::LoadResult load() const override { return {}; }
        std::string save(std::string_view) override { return "write failed"; }
    } store;
    Game g(players(1), 7);
    setup(g);
    std::istringstream in(opening + direct(g) + "menu\ny\nq\n");
    std::ostringstream out;
    CHECK(runConsole(in, out, 7, store) == 0);
    const auto text = out.str();
    EXPECT_TEXT(text, "Warning: could not save achievements (write failed).");
    CHECK(text.find("Warning: could not save") == text.rfind("Warning: could not save"));
}

TEST(console, rules_and_solo_history)
{
    auto text = run("rules target 8\nrules final-draw off\nrules expansion chronicles\n"
                    "target 0\ntarget 1 extra\nfinal-draw nope\nexpansion bogus\n" +
                    opening + "undo\nredo\n");
    CHECK(text.find("Allow undo/redo?") == std::string::npos);
    EXPECT_TEXT(text, "Target score: 8", "Final round draw: off", "Expansion: Forest Chronicles",
                "Use: rules", "Use: rules", "Use: rules", "Use: rules",
                "Rules: target 8 | final draw off | expansion Forest Chronicles", "First player:",
                "Undid last action", "Choose secret objective", "Redid action", "Place (");
}

TEST(console, undo_consent_and_handoff)
{
    const std::string two = "2\nP0\n\nP1\n\n";
    EXPECT_TEXT(run(two + "y\n/cancel\n"), "Allow undo/redo? P0", "Allow undo/redo? P1", "Players [1-4]");
    const auto wait = run(two + "n\nb\nb\nq\nn\n\n1\nq\ny\n\n1\n");
    EXPECT_TEXT(wait, "Quit game? [y/N]", "Press Enter when ", "Quit game? [y/N]");
    CHECK(wait.find("First player:") == std::string::npos);
    const std::string three = "3\nA\n\nB\n\nC\n\n";
    const auto declined = run(three + "y\nn\nundo\nredo\n");
    CHECK(declined.find("Allow undo/redo? C") == std::string::npos);
    EXPECT_TEXT(declined, "Allow undo/redo? A", "Allow undo/redo? B", "Undo/redo disabled",
                "Undo/redo is disabled", "Undo/redo is disabled");
    EXPECT_TEXT(run(three + "yes\ny\ny\nb\nundo\n"), "Allow undo/redo? C", "Undo/redo enabled", "Undid");
    Game g(players(2), 7);
    setup(g);
    EXPECT_TEXT(run(two + "y\ny\nb\nb\n\n1\n\n1\n\n" + direct(g) + "1\n\n\nundo\n\n"),
                "Undo/redo enabled", "You drew", "Undid last action", std::string(60, '\n') +
                "Press Enter when " + g.activePlayer().name(), "Draw [1-6]");
}

TEST(console, kingdom_tag)
{
    std::ostringstream out;
    auto cards = StandardCardFactory{}.createCatalog();
    display::showBoard2D(out, cards, {{{0, 0}, 1, front}}, {}, display::Style::Ascii);
    display::showLegend(out, display::Style::Color);
    EXPECT_TEXT(out.str(), "[F]", "P=Plant(grn)", "[X]=card color only (not a resource)");
}

TEST(console, live_goals_hint_and_ai_seats)
{
    Game g(players(1), 7);
    setup(g);
    const std::string info = "goals\nprogress\nhint\n";
    EXPECT_TEXT(run(opening + info + direct(g) + info),
                "Public Objectives", "Progress:", "Secret Objective", "Progress:", "Projected total:",
                "Progress:", "Projected total:", "Placement Hints (top 3)", "[1] p ", "Placed ",
                "Progress:", "Projected total:", "Progress:", "Projected total:", "Draw Hints", "[1] ");

    const auto hybrid = run("2\nAlice\n\nai heuristic\n\nb\n1\nhint\ngoals\nsave hybrid\n"
                            "menu\ny\nsaves\nload hybrid\nhint\nundo\n");
    EXPECT_TEXT(hybrid, "[AI] Heuristic AI", "Placement Hints", "Projected total:",
                "hybrid | Alice, Heuristic AI [AI]", "Placement Hints",
                "Undid last action", "Choose secret objective [1/2]");
    CHECK(hybrid.find("Allow undo/redo?") == std::string::npos);
    CHECK(hybrid.find("Press Enter when") == std::string::npos);
    EXPECT_TEXT(run("4\nAlice\n\nai\nai invalid\nai random\n\nai random\n\nai greedy Bot Three\n\nsave bots\nsaves\n"),
                "Use: ai random", "Use: ai random",
                "bots | Alice, Random AI [AI], Random AI 2 [AI], Bot Three [AI]");

    achievements::MemoryProfileStore store;
    std::istringstream in("2\nai heuristic\n\nai greedy\n\n\n");
    std::ostringstream out;
    CHECK(runConsole(in, out, 7, store, RuleConfig{5, false}) == 0);
    EXPECT_TEXT(out.str(), "[AI]", "Final scores", "Winner |", "Press Enter for main menu");
    CHECK(!store.load().found);
}

namespace {
const std::string randomOpening = "2\nAlice\n\nai random Bob\n\nb\n1\n";
const std::string aliceTurn = "p 15 f -1 -1\n3\n";

void compareRandomHistory(const std::string& commands)
{
    achievements::MemoryProfileStore profile;
    session::MemoryMatchStore saves;
    std::istringstream in(randomOpening + "save before\n" + aliceTurn + "save after\n" + commands + "save again\n");
    std::ostringstream out;
    CHECK(runConsole(in, out, 1, profile, saves) == 0);
    EXPECT_TEXT(out.str(), "Placed ", "You drew", "[AI] Bob", "Saved match 'again'");
    CHECK(saves.load("after").found && saves.load("after").data == saves.load("again").data);
}
}  // namespace

TEST(console, random_history)
{
    compareRandomHistory("undo\nredo\nundo\nredo\n");
}

TEST(console, random_resume)
{
    compareRandomHistory("load before\ny\n" + aliceTurn);
}

TEST(console, ai_opening_does_not_count)
{
    achievements::MemoryProfileStore profile;
    std::istringstream in(randomOpening);
    std::ostringstream out;
    CHECK(runConsole(in, out, 1, profile) == 0);
    EXPECT_TEXT(out.str(), "First player: Bob", "[AI] Bob");
    CHECK(!profile.load().found);
}

TEST(console, private_draw_resume)
{
    Game game(players(2), 7);
    setup(game);
    const auto ready = "Press Enter when " + game.activePlayer().name();
    const auto start = "2\nP0\n\nP1\n\ny\ny\nb\nb\n\n1\n\n1\n\n" + direct(game) + "save mid\n";
    for (auto path : {"menu\ny\nload mid\n", "load mid\ny\n"}) {
        const auto text = run(start + path + "hand\ngoals\n3\n");
        EXPECT_TEXT(text, "Placed ", "Draw [1-6]", "Saved match 'mid'", ready, "Press Enter or type q");
        const auto tail = text.substr(text.rfind("First player:"));
        CHECK(tail.find("Draw [1-6]") == std::string::npos);
        CHECK(tail.find("Secret Objective") == std::string::npos);
        CHECK(tail.find("You drew") == std::string::npos);
    }
}

TEST(console, private_setup_and_replay)
{
    const std::string setup = "2\nP0\n\nP1\n\ny\ny\nb\nb\n\n1\n\nsave choice\n";
    const auto text = run(setup + "menu\ny\nreplay choice\nend\nlog\nboards\nq\nload choice\n1\nhand\n");
    const auto replay = text.substr(text.find("Replay: choice"));
    EXPECT_TEXT(replay, "P0 chose secret objective", "Press Enter when P1", "Press Enter or type q");
    CHECK(replay.find("Opening Hand") == std::string::npos);
    CHECK(replay.find("Secret Objectives") == std::string::npos);

    // At seed 7, P1 goes directly from choosing an objective to placing.
    const auto place = run(setup + "1\nsave turn\nmenu\ny\nload turn\ngoals\n");
    EXPECT_TEXT(place, "Saved match 'choice'", "Place (", "Saved match 'turn'", "Press Enter when P1");
    const auto resumed = place.substr(place.rfind("First player:"));
    CHECK(resumed.find("Place (") == std::string::npos && resumed.find("Secret Objective") == std::string::npos);
}

TEST(console, mixed_branch_profile)
{
    achievements::MemoryProfileStore profile;
    std::istringstream in(randomOpening + aliceTurn + "undo\nredo\nundo\nundo\n" + aliceTurn +
                          "save fork\nload fork\ny\nreplay\nend\nq\n");
    std::ostringstream out;
    CHECK(runConsole(in, out, 1, profile) == 0);
    EXPECT_TEXT(out.str(), "Redid action", "Undid last action", "Placed ", "Saved match 'fork'", "Replay:");
    const auto data = profile.load().data;
    CHECK(data.find("cards_played=1\n") != std::string::npos);
    CHECK(data.find("corners_covered=1\n") != std::string::npos);
}

TEST(console, resumed_draw_context)
{
    Game g(players(2), 7);
    setup(g);
    const auto start = "2\nP0\n\nP1\n\ny\ny\nb\nb\n\n1\n\n1\n" + direct(g) + "save mid\n";
    for (auto path : {"menu\ny\nload mid\n\n", "load mid\ny\n\n", "undo\nredo\n", "1\n\n\nundo\n\n"}) {
        const auto text = run(start + path);
        const auto resumed = text.substr(text.find("Saved match"));
        const auto after = resumed.substr(resumed.find("Redid action") != std::string::npos
            ? resumed.find("Redid action") : resumed.rfind("Press Enter when"));
        EXPECT_TEXT(after, "Round 1 | Regular", "Scores", "Public Objectives", "Secret Objective",
                    "Board (", "Hand", "Market", "Draw [1-6]");
    }
}

TEST(console, setup_hints_and_target_notice)
{
    auto text = run("standard\nP0\n\nhint\nb\nhint\n1\np 18 f -1 -1\n1\n", 7, RuleConfig{1, true});
    EXPECT_TEXT(text, "Starter Hint", "Objective Hint", "Placed ", "Score target reached", "Draw [1-6]",
                "Final round!");
    CHECK(text.find("1 points") == std::string::npos);
    EXPECT_TEXT(text, "Since last turn", "Tybor took Animal Resource 29");
    CHECK(text.find("Tybor took Animal Resource 29") == text.rfind("Tybor took Animal Resource 29"));
    CHECK(text.find("Score target reached") == text.rfind("Score target reached"));
    const auto ai = run(randomOpening + aliceTurn, 1);
    // Bob starts, so one distinct response is expected on each side of Alice's draw.
    EXPECT_TEXT(ai, "First player: Bob", "Since last turn", "[AI] Bob placed #48 ", "[AI] Bob drew",
                "You drew #", "Since last turn", "[AI] Bob placed #8 ", "[AI] Bob drew");
    for (auto message : {"[AI] Bob placed", "[AI] Bob drew", "Since last turn"}) {
        const auto second = ai.find(message, ai.find(message) + 1);
        CHECK(second != std::string::npos && ai.find(message, second + 1) == std::string::npos);
    }
}

TEST(console, conditional_badges)
{
    auto cards = StandardCardFactory{}.createCatalog();
    for (auto style : {display::Style::Ascii, display::Style::Unicode, display::Style::Color}) {
        for (auto [id, badge] : std::map<int, std::string>{{64,"2C"}, {71,"1Q"}, {42,"1K"}, {43,"1M"}}) {
            std::ostringstream out;
            display::showBoard2D(out, cards, {{{0,0}, id, front}}, {}, style);
            CHECK(out.str().find(badge) != std::string::npos);
        }
    }
}

TEST(console, howto_and_ratings)
{
    const auto text = run("howto\neasy\nA\n\nhowto\nb\nhowto\n1\nundo\n1\nhint\nl 74 f\nl 74 b\n"
                          "howto\np #2\nhowto\nhint\n3\nprogress\n", 1);
    EXPECT_TEXT(text, "howto/help", "HOW TO PLAY", "default 20", "never an x",
                "does not spend", "wins ties", "p #1", "New here?", "Tybor checks",
                "choose starter side [f/b] (hint/howto/help/menu/q)", "HOW TO PLAY",
                "Choose secret objective [1/2] (hint/howto/help/menu/q)", "HOW TO PLAY",
                "Restored (Round 1, Setup objective)",
                "Earn 2 points for every group of 2 Inkwell",
                "Three Objects | Earn 3 points for every set you can see (One Quill, one Inkwell and one Manuscript).",
                "Both sides count by color",
                "Score once at placement", "S=per set",
                "howto/help/menu/q)", "Placement Hints", "rating ",
                "Rating ranks suggestions. Only +N pts are earned immediately.",
                "Missing | 2 Insect", "Try l 74 b", "[2] (1, -1)",
                "HOW TO PLAY", "Placed Insect Gold 74 | +0 pts",
                "howto/help/menu/q)", "HOW TO PLAY",
                "Draw Hints", "rating ",
                "Rating ranks suggestions. Drawing does not score immediate points.",
                "Round 2", "Projected total");
    CHECK(text.find("SetupObjective") == text.npos);
    CHECK(run("help\n").find("HOW TO PLAY") == text.npos);
    CHECK(run("2\nA\n\nB\n\nn\n").find("Tybor checks") == text.npos);
}

TEST(console, chronicles_board_badges)
{
    auto cards = expansions::makeCardFactory(expansions::ExpansionId::Chronicles)->createCatalog();
    for (auto [id, badge] : std::map<int, std::string>{{205, "1S"}, {206, "1S"}, {207, "2S"}, {208, "3S"}}) {
        std::ostringstream out;
        display::showBoard2D(out, cards, {{{}, id, CardSide::Front}}, {}, display::Style::Ascii);
        CHECK(out.str().find(badge) != std::string::npos);
    }
}
