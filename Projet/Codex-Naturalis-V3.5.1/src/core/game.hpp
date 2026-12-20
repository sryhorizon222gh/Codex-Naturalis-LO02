#pragma once

#include "core/events.hpp"
#include "core/player.hpp"

#include <set>

namespace codex {

enum class Phase { SetupStarter, SetupObjective, Place, Draw, Rival, Finished };
enum class RoundStage { Regular, Closing, Final };

struct PlayerSummary {
    std::string name;
    std::optional<PawnColor> color;
    int immediateScore = 0;
    std::size_t handSize = 0;
    bool isRival = false;
};

struct PlayerResult {
    std::string name;
    std::optional<PawnColor> color;
    int immediateScore = 0;
    std::vector<ObjectiveScore> objectives;
    bool isRival = false;
    int objectivePoints() const;
    int total() const;
};

struct GameResult {
    std::vector<PlayerResult> rows;
    std::vector<std::size_t> winners;
    bool decidedByTieBreaker = false;
    bool sharedVictory = false;
};

class Game {
public:
    Game(std::vector<PlayerConfig> players, std::uint32_t seed, RuleConfig rules = {});
    Game(CardCatalog cards, ObjectiveCatalog objectives, std::vector<PlayerConfig> players,
         std::optional<DeckOrder> decks, std::unique_ptr<RivalStrategy> rival,
         std::uint32_t seed, RuleConfig rules = {});

    ActionResult chooseStarterSide(std::size_t seat, CardSide side);
    ActionResult chooseSecretObjective(std::size_t seat, std::size_t choiceIndex);
    ActionResult place(std::size_t seat, CardId card, CardSide side, Coord where);
    ActionResult draw(std::size_t seat, DrawSource source);
    ActionResult rest(std::size_t seat);
    ActionResult playRival();
    bool canRest() const;
    bool drawAllowed() const { return stage_ != RoundStage::Final || rules_.drawOnFinalRound; }

    std::size_t playerCount() const { return players_.size(); }
    const RuleConfig& rules() const { return rules_; }
    const std::vector<GameEvent>& events() const { return events_; }
    const CardCatalog& catalog() const { return catalog_; }
    const ObjectiveCatalog& objectives() const { return objectives_; }
    const Market& market() const { return market_; }
    const Player& playerAt(std::size_t seat) const { return players_.at(seat); }
    const Player& activePlayer() const;
    std::vector<PlayerSummary> scores() const;
    const std::vector<ObjectiveId>& publicObjectives() const;
    const RivalStrategy* rival() const { return rival_.get(); }
    Phase phase() const { return phase_; }
    RoundStage stage() const { return stage_; }
    int round() const { return round_; }
    std::size_t firstPlayer() const { return first_; }
    std::size_t actor() const { return actor_; }
    std::optional<EndReason> endReason() const { return endReason_; }
    const std::optional<GameResult>& result() const { return result_; }

private:
    void dealOpening();
    void completePlacement();
    void endTurn();
    void finish();
    std::size_t seats() const;


    CardCatalog catalog_;
    ObjectiveCatalog objectives_;
    std::unique_ptr<RivalStrategy> rival_;
    friend class GameStateValidator;
    std::set<CardId> initialPlayable_;
    Market market_;
    RuleConfig rules_;
    std::vector<GameEvent> events_;
    bool roundProgress_ = false;
    std::vector<Player> players_;
    std::vector<ObjectiveId> objectiveOrder_;
    std::vector<ObjectiveId> publicObjectives_;
    bool objectivesRevealed_ = false;
    Phase phase_ = Phase::SetupStarter;
    RoundStage stage_ = RoundStage::Regular;
    int round_ = 1;
    std::size_t first_ = 0;
    std::size_t actor_ = 0;
    std::optional<EndReason> endReason_;
    std::optional<GameResult> result_;
};

}  // namespace codex
