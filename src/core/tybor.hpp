#pragma once

#include "core/market.hpp"
#include "core/rules.hpp"
#include "core/scoring.hpp"

namespace canopy {

enum class Decision { Score, Five, Objective, Field, Fallback };
struct TyborMove {
    Source source;
    CardId card;
    Decision decision;
    int points;
};

constexpr std::size_t tyborWinner(int human, int tybor) { return human > tybor ? 0 : 1; }

using PublicGoals = std::array<std::size_t, RuleConfig::publicGoalCount>;
DeckOrder prepareTybor(const Catalog& catalog, DeckOrder decks, Rival& rival, Opponent level);
std::optional<TyborMove> takeColumn(const Catalog& catalog, Market& market, Rival& rival,
                                     const PublicGoals& objectives, bool right);
const char* explain(Decision decision);
}  // namespace canopy
