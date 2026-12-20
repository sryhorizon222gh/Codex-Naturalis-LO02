#pragma once

#include "test_harness.hpp"
#include "core/factory.hpp"
#include "core/game.hpp"

#include <algorithm>
#include <set>

namespace test {
using namespace codex;
inline constexpr auto front = CardSide::Front;
inline constexpr auto back = CardSide::Back;

inline std::vector<PlayerConfig> players(int n)
{
    std::vector<PlayerConfig> result;
    for (int i = 0; i < n; ++i)
        result.push_back({"P" + std::to_string(i), static_cast<PawnColor>(i)});
    return result;
}

inline void setup(Game& g)
{
    while (g.phase() == Phase::SetupStarter) CHECK(g.chooseStarterSide(g.actor(), back));
    while (g.phase() == Phase::SetupObjective) CHECK(g.chooseSecretObjective(g.actor(), 0));
    CHECK(g.phase() == Phase::Place && g.actor() == g.firstPlayer());
}

inline DrawSource available(const Game& g)
{
    for (auto source : kAllDrawSources)
        if (g.market().canDraw(source)) return source;
    throw Failure("No draw source");
}

inline void playCard(Game& g, CardSide side = back)
{
    const auto& p = g.activePlayer();
    const auto id = p.hand().at(0);
    const auto spots = p.board().legalPositions(g.catalog(), id, side);
    CHECK(!spots.empty());
    CHECK(g.place(g.actor(), id, side, spots.front()));
}

inline void advance(Game& g)
{
    CHECK(g.round() < 100);
    if (g.phase() == Phase::Rival) CHECK(g.playRival());
    else if (g.phase() == Phase::Draw) CHECK(g.draw(g.actor(), available(g)));
    else {
        CHECK(g.phase() == Phase::Place);
        playCard(g);
    }
}

inline void finish(Game& g)
{
    while (g.phase() != Phase::Finished) advance(g);
    CHECK(g.result());
}

}  // namespace test
