#pragma once

#include "core/market.hpp"
#include "core/objective.hpp"

namespace codex {

enum class RivalDecision { Score, FivePoint, ObjectiveMatch, Resource, Fallback };
const char* explainDecision(RivalDecision);

struct RivalMove {
    DrawSource source;
    CardId cardId;
    RivalDecision decision;
    int points = 0;
};

class RivalStrategy {
public:
    virtual ~RivalStrategy() = default;
    virtual std::string name() const = 0;
    virtual std::string difficultyLabel() const = 0;
    virtual void prepare(const CardCatalog&, DeckOrder&) = 0;
    virtual std::vector<RivalMove> takeTurn(const CardCatalog&, Market&, const ObjectiveCatalog&,
                                            const std::vector<ObjectiveId>&) = 0;
    virtual int score() const = 0;
    virtual std::size_t startingResourceCount() const { return 0; }
    virtual int startingScore() const = 0;
    virtual const ResourceBag& resources() const = 0;
    virtual const std::vector<CardId>& draftedCards() const = 0;
    virtual bool winsTie(int humanScore, int rivalScore) const = 0;
};

class TyborAI final : public RivalStrategy {
public:
    explicit TyborAI(RivalDifficulty difficulty = RivalDifficulty::Standard);
    std::string name() const override { return "Tybor"; }
    std::string difficultyLabel() const override { return toString(difficulty_); }
    void prepare(const CardCatalog&, DeckOrder&) override;
    std::vector<RivalMove> takeTurn(const CardCatalog&, Market&, const ObjectiveCatalog&,
                                    const std::vector<ObjectiveId>&) override;
    int score() const override { return score_; }
    std::size_t startingResourceCount() const override { return difficulty_ == RivalDifficulty::Easy ? 2U : 4U; }
    int startingScore() const override { return difficulty_ == RivalDifficulty::Hard ? 4 : 0; }
    const ResourceBag& resources() const override { return resources_; }
    const std::vector<CardId>& draftedCards() const override { return drafted_; }
    bool winsTie(int humanScore, int rivalScore) const override { return rivalScore >= humanScore; }

private:
    void collect(const Card&);
    RivalDifficulty difficulty_;
    int score_;
    ResourceBag resources_;
    std::vector<CardId> drafted_;
};

}  // namespace codex
