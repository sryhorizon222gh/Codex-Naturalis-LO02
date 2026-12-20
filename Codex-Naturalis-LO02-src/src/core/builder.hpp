#pragma once

#include "core/factory.hpp"
#include "core/game.hpp"

namespace codex {

class GameBuilder {
public:
    GameBuilder& withSeed(std::uint32_t seed);
    GameBuilder& withRules(RuleConfig rules);
    GameBuilder& withTargetScore(int score);
    GameBuilder& withDrawOnFinalRound(bool enabled);
    GameBuilder& withRivalDifficulty(RivalDifficulty difficulty);
    GameBuilder& addPlayer(std::string name, PawnColor color);
    GameBuilder& addPlayers(std::vector<PlayerConfig> players);
    GameBuilder& withCardFactory(std::unique_ptr<CardFactory> factory);
    GameBuilder& withObjectiveFactory(std::unique_ptr<ObjectiveFactory> factory);
    GameBuilder& withCatalogs(CardCatalog cards, ObjectiveCatalog objectives);
    GameBuilder& withFixedDeck(DeckOrder decks);
    GameBuilder& withRival(std::unique_ptr<RivalStrategy> rival);
    Game build();

private:
    std::uint32_t seed_ = 0;
    RuleConfig rules_;
    std::vector<PlayerConfig> players_;
    std::unique_ptr<CardFactory> cardFactory_;
    std::unique_ptr<ObjectiveFactory> objectiveFactory_;
    std::optional<CardCatalog> cards_;
    std::optional<ObjectiveCatalog> objectives_;
    std::optional<DeckOrder> decks_;
    std::optional<std::unique_ptr<RivalStrategy>> rival_;
};

}  // namespace codex
