#include "core/builder.hpp"

namespace codex {

GameBuilder& GameBuilder::withSeed(std::uint32_t seed)
{
    seed_ = seed;
    return *this;
}

GameBuilder& GameBuilder::withRules(RuleConfig rules)
{
    rules_ = rules;
    return *this;
}

GameBuilder& GameBuilder::withTargetScore(int score)
{
    rules_.triggerScore = score;
    return *this;
}

GameBuilder& GameBuilder::withDrawOnFinalRound(bool enabled)
{
    rules_.drawOnFinalRound = enabled;
    return *this;
}

GameBuilder& GameBuilder::withRivalDifficulty(RivalDifficulty difficulty)
{
    rules_.rivalDifficulty = difficulty;
    return *this;
}

GameBuilder& GameBuilder::addPlayer(std::string name, PawnColor color)
{
    players_.push_back({std::move(name), color});
    return *this;
}

GameBuilder& GameBuilder::addPlayers(std::vector<PlayerConfig> players)
{
    for (auto& player : players) players_.push_back(std::move(player));
    return *this;
}

GameBuilder& GameBuilder::withCardFactory(std::unique_ptr<CardFactory> factory)
{
    cardFactory_ = std::move(factory);
    return *this;
}

GameBuilder& GameBuilder::withObjectiveFactory(std::unique_ptr<ObjectiveFactory> factory)
{
    objectiveFactory_ = std::move(factory);
    return *this;
}

GameBuilder& GameBuilder::withCatalogs(CardCatalog cards, ObjectiveCatalog objectives)
{
    cards_ = std::move(cards);
    objectives_ = std::move(objectives);
    return *this;
}

GameBuilder& GameBuilder::withFixedDeck(DeckOrder decks)
{
    decks_ = std::move(decks);
    return *this;
}

GameBuilder& GameBuilder::withRival(std::unique_ptr<RivalStrategy> rival)
{
    rival_ = std::move(rival);
    return *this;
}

Game GameBuilder::build()
{
    auto cards = cards_ ? std::move(*cards_) :
        cardFactory_ ? cardFactory_->createCatalog() : StandardCardFactory{}.createCatalog();
    auto objectives = objectives_ ? std::move(*objectives_) :
        objectiveFactory_ ? objectiveFactory_->createCatalog() : StandardObjectiveFactory{}.createCatalog();
    std::unique_ptr<RivalStrategy> rival;
    if (rival_) rival = std::move(*rival_);
    else if (players_.size() == 1) rival = std::make_unique<TyborAI>(rules_.rivalDifficulty);
    return Game(std::move(cards), std::move(objectives), std::move(players_), std::move(decks_),
                std::move(rival), seed_, rules_);
}

}  // namespace codex
