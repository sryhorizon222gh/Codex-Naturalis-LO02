#pragma once

#include <optional>

namespace canopy {

struct RuleConfig {
    std::optional<int> regularRounds = std::nullopt;
    int triggerScore = 20;
    bool drawOnFinalRound = true;

    static constexpr int openingFields = 2;
    static constexpr int openingSurveys = 1;
    static constexpr int handSize = openingFields + openingSurveys;
    static constexpr int publicGoalCount = 2;
    static constexpr int offeredGoalCount = 2;

    static RuleConfig classic() { return {}; }
    static RuleConfig quick() { return {8, 20, false}; }
};

}  // namespace canopy
