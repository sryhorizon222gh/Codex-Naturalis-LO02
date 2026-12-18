#pragma once

#include <optional>

namespace canopy {

enum class Opponent { Easy, Standard, Hard };

struct RuleConfig {
    int triggerScore = 20;
    bool drawOnFinalRound = true;
    Opponent opponent = Opponent::Standard;

    static RuleConfig foundation(Opponent opponent = Opponent::Standard) {
        RuleConfig r;
        r.opponent = opponent;
        return r;
    }

    int scoreTarget() const { return triggerScore; }

    static constexpr int openingFields = 2;
    static constexpr int openingSurveys = 1;
    static constexpr int handSize = openingFields + openingSurveys;
    static constexpr int publicGoalCount = 2;
    static constexpr int offeredGoalCount = 2;

    static RuleConfig classic() { return {}; }
};

}  // namespace canopy
