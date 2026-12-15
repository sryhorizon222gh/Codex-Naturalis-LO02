#pragma once

#include <optional>

namespace canopy {

enum class Opponent { Ranger, Easy, Standard, Hard };

struct RuleConfig {
    std::optional<int> regularRounds = std::nullopt;
    int triggerScore = 20;
    bool drawOnFinalRound = true;

    bool atlas = false;
    Opponent opponent = Opponent::Ranger;

    bool base = false;

    static RuleConfig foundation(Opponent opponent = Opponent::Ranger) {
        RuleConfig r;
        r.base = true;
        r.opponent = opponent;
        return r;
    }

    int scoreTarget(bool solo) const {
        return !solo && atlas && regularRounds == 8 && triggerScore == 20 ? 12 : triggerScore;
    }

    static RuleConfig tybor(Opponent level) {
        RuleConfig result;
        result.atlas = true;
        result.opponent = level;
        return result;
    }

    static constexpr int openingFields = 2;
    static constexpr int openingSurveys = 1;
    static constexpr int handSize = openingFields + openingSurveys;
    static constexpr int publicGoalCount = 2;
    static constexpr int offeredGoalCount = 2;

    static RuleConfig classic() { return {}; }
    static RuleConfig quick() { return {8, 20, false}; }
};

}  // namespace canopy
