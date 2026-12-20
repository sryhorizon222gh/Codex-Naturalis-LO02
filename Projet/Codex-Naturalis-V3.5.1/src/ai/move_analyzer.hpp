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
    int openCornerDelta = 0;  // Change in distinct geometric sites.
    int coveredCorners = 0;
    double score = 0.0;
};

struct RivalForecast {
    int low;
    int high;
    bool guaranteedWin;
};

struct DrawEvaluation {
    DrawSource source = DrawSource::ResourceDeck;
    double score = 0.0;
    std::optional<RivalForecast> tybor{};
};

struct HeuristicWeights {
    double immediatePoints = 4.0;
    double objectiveDelta = 4.0;
    double resourceDelta = 1.2;
    double openCornerDelta = 0.6;
    double goldPlayability = 1.5;
    double permanentResource = 0.6;
    double lateDevelopment = 0.5;
};

class MoveAnalyzer {
public:
    static std::vector<PlacementEvaluation> analyzePlacements(
        const PlayerView& view, const HeuristicWeights& weights = {});
    static std::vector<PlacementEvaluation> topPlacements(
        const PlayerView& view, std::size_t limit, const HeuristicWeights& weights = {});
    static std::vector<PlacementEvaluation> analyzeCard(
        const PlayerView& view, CardId card, CardSide side, const HeuristicWeights& weights = {});
    static std::vector<DrawEvaluation> analyzeDraws(
        const PlayerView& view, const HeuristicWeights& weights = {});
    static CardSide recommendStarterSide(const PlayerView& view);
    static std::size_t recommendSecretObjective(const PlayerView& view);
};

}  // namespace codex::ai
