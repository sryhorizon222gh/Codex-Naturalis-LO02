#include "console/console.hpp"
#include "core/game.hpp"
#include "test.hpp"

#include <sstream>
#include <string>
#include <utility>

using namespace canopy;

namespace {

std::string run(std::string commands, unsigned seed)
{
    std::istringstream input(std::move(commands));
    std::ostringstream output;
    CHECK(runConsole(input, output, seed) == 0);
    return output.str();
}

std::string fullGame(const std::vector<std::string>& names, unsigned seed, bool quick = false)
{
    Game game(names, seed, quick ? RuleConfig::quick() : RuleConfig::classic());
    std::ostringstream script;
    if (quick) script << "quick\n";
    script << names.size() << '\n';
    for (const auto& name : names) {
        script << name << '\n';
    }
    while (game.phase() == Phase::Setup) {
        if (names.size() > 1) {
            script << '\n';
        }
        script << "b 1\n";
        CHECK(game.setup(game.actor(), Side::Back, 0));
    }

    while (game.phase() != Phase::Finished) {
        CHECK(game.phase() == Phase::Place);
        if (names.size() > 1) {
            script << '\n';
        }
        const auto seat = game.actor();
        const auto card = game.activePlayer().hand.front();
        const auto positions = game.activePlayer().board.legalPositions(game.catalog(), card, Side::Back);
        CHECK(!positions.empty());
        const auto where = positions.front();
        script << "l 1 b\np 1 b 0 0\np 1 b " << where.x << ' ' << where.y << '\n';
        CHECK(game.place(seat, card, Side::Back, where));
        if (game.phase() == Phase::Draw) {
            for (std::size_t i = 0; i < drawSources.size(); ++i) {
                if (game.market().canDraw(drawSources[i])) {
                    script << "7\n" << i + 1 << '\n';
                    CHECK(game.draw(seat, drawSources[i]));
                    break;
                }
            }
        }
        if (game.phase() == Phase::Rival) {
            CHECK(game.playRival());
        }
    }
    script << "\nq\n";
    auto output = run(script.str(), seed);
    CHECK(output.find("Final scores") != std::string::npos);
    for (const auto& row : game.result()->rows) {
        CHECK(output.find(row.name + " | total " + std::to_string(row.total())) != std::string::npos);
    }
    CHECK(output.find("That coordinate is occupied.") != std::string::npos);
    CHECK(output.find("pts, covers") != std::string::npos);
    CHECK(output.find("Legal coordinates") != std::string::npos);
    CHECK(output.find("Winner") != std::string::npos || output.find("Tie") != std::string::npos);
    CHECK(output.find("Players [1-4] or q", output.find("Final scores")) != std::string::npos);
    return output;
}

}  // namespace

void consoleTests()
{
    const auto modes = run("quick\nclassic\nq\n", 25);
    CHECK(modes.find("Quick (8 rounds + final)") < modes.rfind("Classic (no round cap)"));
    const auto bounded = run("0\n2 extra\n1\n   \nAda\na 8\nb 1\nl 0 b\np 1 b 9999999999999 0\n", 12);
    CHECK(bounded.find("Enter a player count from 1 to 4") != std::string::npos);
    CHECK(bounded.find("Enter a name") != std::string::npos);
    const auto setup = bounded.find("Setup for Ada");
    const auto openingHand = bounded.find("Opening hand", setup);
    const auto firstTurn = bounded.find("Round 1");
    CHECK(setup < openingHand && openingHand < firstTurn);
    CHECK(bounded.find("Use f or b followed by 1 or 2") != std::string::npos);
    CHECK(bounded.find("Use l CARD f|b or p CARD f|b X Y") != std::string::npos);
    CHECK(bounded.find("Goodbye.") != std::string::npos);

    CHECK(run("4\nA\nB\nC\nD\nq\n", 23).find("Pass the keyboard") != std::string::npos);
    CHECK(run("1\n", 23).find("Goodbye.") != std::string::npos);
    const auto solo = fullGame({"Ada"}, 12);
    CHECK(solo.find("Ranger took") != std::string::npos);
    CHECK(solo.find("Final round") != std::string::npos);
    const auto fast = fullGame({"Ada", "Lin"}, 34, true);
    CHECK(fast.find("round limit reached") != std::string::npos);
    CHECK(fast.find("do not draw") != std::string::npos);
    const auto paired = fullGame({"Ada", "Lin"}, 34);
    CHECK(paired.find("Pass the keyboard to Lin") != std::string::npos);
    CHECK(paired.find("Ranger took") == std::string::npos);
    fullGame({"Ada", "Lin", "Sam"}, 51);
    fullGame({"Ada", "Lin", "Sam", "Bea"}, 90);
}
