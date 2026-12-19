#pragma once

#include "ai/player_view.hpp"

namespace codex::ai {

struct PlacementEvaluation {
    CardId card = 0;
    CardSide side = CardSide::Front;
    Coord where{};
    int immediatePoints = 0;
    int objectiveDelta = 0;
    int resourceDelta = 0;
    int openCornerDelta = 0;
    int coveredCorners = 0;
    double score = 0.0;
};

struct DrawEvaluation {
    DrawSource source = DrawSource::ResourceDeck;
    double score = 0.0;
};

struct HeuristicWeights {
    double immediatePoints = 4.0;
    double objectiveDelta = 5.0;
    double resourceDelta = 1.2;
    double openCornerDelta = 0.6;
    double goldPlayability = 1.5;
};

class MoveAnalyzer {
public:
    static std::vector<PlacementEvaluation> analyzePlacements(
        const PlayerView& view, const HeuristicWeights& weights = {});
    static std::vector<PlacementEvaluation> analyzeCard(
        const PlayerView& view, CardId card, CardSide side, const HeuristicWeights& weights = {});
    static std::vector<DrawEvaluation> analyzeDraws(
        const PlayerView& view, const HeuristicWeights& weights = {});
    static CardSide recommendStarterSide(const PlayerView& view);
    static std::size_t recommendSecretObjective(const PlayerView& view);
};

}  // namespace codex::ai
