#include "console/display.hpp"
#include "core/game.hpp"

#include <iostream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace canopy;

namespace {

int failures = 0;

void check(bool cond, const char* msg)
{
    if (!cond) {
        std::cerr << "FAIL: " << msg << '\n';
        ++failures;
    }
}

void testStarter85ThreePermanentResources()
{
    const auto cat = baseCatalog();
    Board b;
    b.start(cat, 85, Side::Front);
    const auto vis = b.visible(cat);
    check(count(vis, Symbol::Rain) == 1, "Starter 85 must include Animal");
    check(count(vis, Symbol::Wind) == 1, "Starter 85 must include Insect");
    check(count(vis, Symbol::Fern) == 1, "Starter 85 must include Plant (3rd permanent resource)");
}

void testDiagonalGapRejected()
{
    const auto cat = baseCatalog();
    Board b;
    b.start(cat, 83, Side::Back);  // 4 open corners
    // Place 2 adjacent Fungi cards SW->NE, leave a gap, then 1 more Fungi on the same diagonal.
    // Demo's bug failed to check |delta|==1 and wrongly awarded 2 points for the disconnected triple.
    check(static_cast<bool>(b.place(cat, 1, Side::Back, {1, -1})), "place fungi 1");
    check(static_cast<bool>(b.place(cat, 2, Side::Back, {2, -2})), "place fungi 2");
    // Bridge around with Plant cards to reach (4, -4) while leaving (3, -3) empty.
    check(static_cast<bool>(b.place(cat, 11, Side::Back, {3, -1})), "place bridge 1");
    check(static_cast<bool>(b.place(cat, 12, Side::Back, {4, -2})), "place bridge 2");
    check(static_cast<bool>(b.place(cat, 13, Side::Back, {5, -3})), "place bridge 3");
    check(static_cast<bool>(b.place(cat, 3, Side::Back, {4, -4})), "place fungi 3 across gap");

    const auto& fungiDiag = baseGoals().at(0);  // SW to NE consecutive Fungi
    check(scoreGoal(cat, b, fungiDiag).points == 0, "Disconnected diagonal Fungi must score 0");

    // Fill (3, -3) with a Fungi card -> now 4 consecutive Fungi on diagonal -> max 1 disjoint triple = 2 pts.
    check(static_cast<bool>(b.place(cat, 4, Side::Back, {3, -3})), "fill gap with fungi 4");
    check(scoreGoal(cat, b, fungiDiag).points == 2, "4 consecutive Fungi must yield 1 disjoint group (2 pts)");
}

void testTieBreakByGoalPointsNotCardCount()
{
    ResultRow a;
    a.name = "Alice";
    a.immediate = 14;
    a.goals = {{"G1", 2, 6}, {"G2", 0, 0}, {"G3", 0, 0}};  // total 20, goalPts 6, 1 goal card

    ResultRow b;
    b.name = "Bob";
    b.immediate = 16;
    b.goals = {{"G1", 1, 2}, {"G2", 1, 2}, {"G3", 0, 0}};  // total 20, goalPts 4, 2 goal cards

    const auto w = winners({a, b});
    check(w.size() == 1 && w.front() == 0, "Tie-break must use total goal points, not count of completed goal cards");
}

void testRandomFirstPlayer()
{
    std::set<std::size_t> seen;
    for (std::uint32_t seed = 1; seed <= 48; ++seed) {
        Game g({"A", "B", "C", "D"}, seed, RuleConfig::foundation());
        seen.insert(g.firstPlayer());
    }
    check(seen.size() >= 3, "First player must be randomized across seeds (not fixed host 0)");
}

void testBaseClosedCornerOnOpenOldAllowed()
{
    const auto cat = baseCatalog();
    Board b;
    b.start(cat, 85, Side::Front);  // NW & NE open, SE & SW closed
    // Card 1 front SE is closed (8); placing at (-1,-1) covers starter 85's open NW (7) -> allowed in Base 102.
    check(static_cast<bool>(b.place(cat, 1, Side::Front, {-1, -1})), "New closed corner on open old NW should succeed in Base 102");
    // Try placing card 1 front onto closed SE (1,1) -> must be rejected
    check(!static_cast<bool>(b.place(cat, 1, Side::Back, {1, 1})), "Covering closed old SE corner must fail");
}

void testFinalRoundDoesNotRollback()
{
    // Play a fast Base 102 game until stage reaches Final; verify stage is monotonic (never reverts).
    Game g({"A", "B"}, 77, RuleConfig::foundation());
    while (g.phase() == Phase::Setup) check(static_cast<bool>(g.setup(g.actor(), Side::Back, 0)), "setup");
    int maxStage = 0;
    for (int step = 0; step < 300 && g.phase() != Phase::Finished; ++step) {
        const int cur = static_cast<int>(g.stage());
        check(cur >= maxStage, "RoundStage must never regress from Final back to Closing");
        maxStage = std::max(maxStage, cur);
        if (g.phase() == Phase::Place) {
            const auto& p = g.activePlayer();
            bool placed = false;
            for (auto cid : p.hand) {
                for (auto side : {Side::Front, Side::Back}) {
                    auto pos = p.board.legalPositions(g.catalog(), cid, side);
                    if (!pos.empty()) {
                        check(static_cast<bool>(g.place(g.actor(), cid, side, pos.front())), "place");
                        placed = true;
                        break;
                    }
                }
                if (placed) break;
            }
            if (!placed) check(static_cast<bool>(g.rest(g.actor())), "rest");
        } else if (g.phase() == Phase::Draw) {
            for (auto src : drawSources) {
                if (g.market().canDraw(src)) {
                    check(static_cast<bool>(g.draw(g.actor(), src)), "draw");
                    break;
                }
            }
        }
    }
    check(g.phase() == Phase::Finished, "Game should finish cleanly");
}

void testSkipOfflineTurn()
{
    Game g({"A", "B"}, 99, RuleConfig::foundation());
    check(g.phase() == Phase::Setup && g.actor() == 0, "initial setup seat 0");
    check(static_cast<bool>(g.skipOfflineTurn(0)), "skip offline setup");
    check(g.actor() == 1, "advanced to seat 1");
    check(static_cast<bool>(g.setup(1, Side::Back, 0)), "setup seat 1");
    check(g.phase() == Phase::Place, "entered place phase");
    const auto first = g.actor();
    check(static_cast<bool>(g.skipOfflineTurn(first)), "skip offline place");
    check(g.actor() != first, "turn moved to next player after skip");
}

void testConsole2DRenderer()
{
    const auto cat = baseCatalog();
    std::vector<display::PlacedTile> tiles{
        {{0, 0}, 85, Side::Front},
        {{1, -1}, 1, Side::Back},
    };
    std::vector<Coord> spots{{-1, -1}, {2, -2}};

    std::ostringstream ascii, uni, color;
    display::showBoard2D(ascii, cat, tiles, spots, display::Style::Ascii);
    display::showBoard2D(uni, cat, tiles, spots, display::Style::Unicode);
    display::showBoard2D(color, cat, tiles, spots, display::Style::Color);

    const std::string a = ascii.str();
    const std::string u = uni.str();
    const std::string c = color.str();
    check(a.find("AIP") != std::string::npos || a.find("PIA") != std::string::npos, "ASCII board renders starter 85's 3 center symbols");
    check(a.find("[1]") != std::string::npos && a.find("[2]") != std::string::npos, "ASCII board labels legal spots");
    check(a.find("\033[") == std::string::npos, "ASCII mode emits no ANSI escapes");
    check(u.find("┌") != std::string::npos, "Unicode mode emits box-drawing characters");
    check(c.find("\033[") != std::string::npos, "Color mode emits ANSI color codes");
}

}  // namespace

int main()
{
    testStarter85ThreePermanentResources();
    testDiagonalGapRejected();
    testTieBreakByGoalPointsNotCardCount();
    testRandomFirstPlayer();
    testBaseClosedCornerOnOpenOldAllowed();
    testFinalRoundDoesNotRollback();
    testSkipOfflineTurn();
    testConsole2DRenderer();
    if (failures == 0) {
        std::cout << "v2_regression: all 8 checks passed.\n";
        return 0;
    }
    std::cerr << "v2_regression: " << failures << " check(s) failed.\n";
    return 1;
}
