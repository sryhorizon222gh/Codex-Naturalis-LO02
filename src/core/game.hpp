#pragma once

#include "core/market.hpp"
#include "core/scoring.hpp"

#include <optional>
#include <string>
#include <vector>

namespace canopy {

enum class Phase { Setup, Place, Draw, Rival, Finished };
enum class RoundStage { Regular, Closing, Final };
enum class EndReason { RoundLimit, ScoreTarget, EmptyDecks };

struct Limits {
    int regularRounds = 8;
    int triggerScore = 20;
};

struct Player {
    std::string name;
    CardId camp;
    std::array<std::size_t, 2> offeredGoals{};
    std::optional<std::size_t> privateGoal;
    std::vector<CardId> hand;
    Board board;
    int immediate = 0;
};

struct PlayerSummary {
    std::string name;
    int immediate;
    std::size_t handSize;
};

struct ActionResult {
    std::string error;
    std::optional<CardId> card;
    int points = 0;
    std::optional<Source> source;

    explicit operator bool() const { return error.empty(); }
};

struct ResultRow {
    std::string name;
    int immediate;
    std::vector<GoalScore> goals;

    int goalPoints() const;
    int total() const;
};

struct Result {
    std::vector<ResultRow> rows;
    std::vector<std::size_t> winners;
};

std::vector<std::size_t> winners(const std::vector<ResultRow>& rows, bool solo);

class Game {
public:
    Game(std::vector<std::string> names, std::uint32_t seed);
    Game(Catalog catalog, std::vector<std::string> names, std::optional<DeckOrder> supply,
         std::uint32_t seed, Limits limits = {});

    ActionResult setup(std::size_t actor, Side campSide, std::size_t goalChoice);
    ActionResult place(std::size_t actor, CardId card, Side side, Coord where);
    ActionResult draw(std::size_t actor, Source source);
    ActionResult rest(std::size_t actor);
    ActionResult playRival();
    bool canRest() const;

    const Catalog& catalog() const { return catalog_; }
    const Market& market() const { return market_; }
    const Player& playerAt(std::size_t seat) const { return players_.at(seat); }
    const Player& activePlayer() const;
    std::vector<PlayerSummary> scores() const;
    const std::array<std::size_t, 2>& publicGoals() const { return publicGoals_; }
    const std::optional<Rival>& rival() const { return rival_; }
    Phase phase() const { return phase_; }
    RoundStage stage() const { return stage_; }
    int round() const { return round_; }
    std::size_t actor() const { return actor_; }
    std::optional<EndReason> endReason() const { return endReason_; }
    const std::optional<Result>& result() const { return result_; }

private:
    void completePlacement();
    void endTurn();
    void finish();
    std::size_t seats() const;

    Catalog catalog_;
    Market market_;
    Limits limits_;
    std::vector<Player> players_;
    std::array<std::size_t, 2> publicGoals_{};
    std::optional<Rival> rival_;
    Phase phase_ = Phase::Setup;
    RoundStage stage_ = RoundStage::Regular;
    int round_ = 1;
    std::size_t first_ = 0;
    std::size_t actor_ = 0;
    std::optional<EndReason> endReason_;
    std::optional<Result> result_;
};

}  // namespace canopy
