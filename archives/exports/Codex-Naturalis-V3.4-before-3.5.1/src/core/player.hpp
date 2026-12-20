#pragma once

#include "core/board.hpp"

namespace codex {

struct PlayerConfig {
    std::string name;
    PawnColor color;
};

class Player {
public:
    Player(PlayerConfig config, CardId starter);
    const std::string& name() const { return name_; }
    PawnColor color() const { return color_; }
    CardId starterCard() const { return starterCard_; }
    std::optional<CardSide> starterSide() const { return starterSide_; }
    const std::vector<ObjectiveId>& offeredObjectives() const { return offeredObjectives_; }
    std::optional<ObjectiveId> secretObjective() const { return secretObjective_; }
    const std::vector<CardId>& hand() const { return hand_; }
    const Board& board() const { return board_; }
    int immediateScore() const { return immediateScore_; }
    bool hasCardInHand(CardId) const;

    void setStarterSide(CardSide side) { starterSide_ = side; }
    void setOfferedObjectives(std::vector<ObjectiveId> ids) { offeredObjectives_ = std::move(ids); }
    void setSecretObjective(ObjectiveId);
    void addToHand(CardId);
    bool removeFromHand(CardId);
    void addPoints(int points) { immediateScore_ += points; }

private:
    friend class Game;
    std::string name_;
    PawnColor color_;
    CardId starterCard_;
    std::optional<CardSide> starterSide_;
    std::vector<ObjectiveId> offeredObjectives_;
    std::optional<ObjectiveId> secretObjective_;
    std::vector<CardId> hand_;
    Board board_;
    int immediateScore_ = 0;
};

}  // namespace codex
