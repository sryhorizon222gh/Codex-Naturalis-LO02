#pragma once

#include "core/game.hpp"

namespace codex::ai {

// A copy contains only the public display, never the underlying decks.
class MarketView {
public:
    MarketView(const Market&, const CardCatalog&);
    std::optional<CardId> visible(DrawSource) const;
    bool canDraw(DrawSource) const;
    bool canDrawAny() const;
    bool decksEmpty() const { return !sizes_[0] && !sizes_[1]; }
    std::size_t deckSize(CardCategory) const;
    std::optional<Kingdom> topKingdom(CardCategory) const;
    std::optional<Kingdom> topKingdom(const CardCatalog&, CardCategory kind) const { return topKingdom(kind); }

private:
    Market::Display slots_{};
    std::array<std::size_t, 2> sizes_{};
    std::array<std::optional<Kingdom>, 2> tops_{};
};

class PlayerView {
public:
    PlayerView(const Game& game, std::size_t seat);
    std::size_t decisionIndex() const;
    std::optional<int> tyborFinalScore(const Market::Display&) const;
    std::size_t seat() const { return seat_; }
    std::size_t playerCount() const { return game_->playerCount(); }
    Phase phase() const { return game_->phase(); }
    RoundStage stage() const { return game_->stage(); }
    int round() const { return game_->round(); }
    std::size_t actor() const { return game_->actor(); }
    std::size_t firstPlayer() const { return game_->firstPlayer(); }
    bool drawAllowed() const { return game_->drawAllowed(); }
    bool canRest() const { return game_->canRest(); }
    const RuleConfig& rules() const { return game_->rules(); }
    const CardCatalog& catalog() const { return game_->catalog(); }
    const ObjectiveCatalog& objectives() const { return game_->objectives(); }
    MarketView market() const { return {game_->market(), catalog()}; }
    const std::vector<ObjectiveId>& publicObjectives() const { return game_->publicObjectives(); }
    std::vector<PlayerSummary> scores() const { return game_->scores(); }
    const Board& boardOf(std::size_t seat) const { return game_->playerAt(seat).board(); }
    const std::string& selfName() const { return game_->playerAt(seat_).name(); }
    const Board& selfBoard() const { return game_->playerAt(seat_).board(); }
    const std::vector<CardId>& selfHand() const { return game_->playerAt(seat_).hand(); }
    int selfImmediateScore() const { return game_->playerAt(seat_).immediateScore(); }
    CardId selfStarterCard() const { return game_->playerAt(seat_).starterCard(); }
    std::optional<CardSide> selfStarterSide() const { return game_->playerAt(seat_).starterSide(); }
    const std::vector<ObjectiveId>& selfOfferedObjectives() const { return game_->playerAt(seat_).offeredObjectives(); }
    std::optional<ObjectiveId> selfSecretObjective() const { return game_->playerAt(seat_).secretObjective(); }

private:
    const Game* game_;
    std::size_t seat_;
};

}  // namespace codex::ai
