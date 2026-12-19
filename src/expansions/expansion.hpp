#pragma once

#include "core/factory.hpp"
#include "core/game.hpp"

#include <string_view>

namespace codex::expansions {

enum class ExpansionId { Standard, Chronicles };
const char* toString(ExpansionId);
const char* displayName(ExpansionId);
std::optional<ExpansionId> expansionFrom(std::string_view text);

class SymbolSetBonus final : public BonusStrategy {
public:
    SymbolSetBonus(int pointsPerSet, std::string label, std::vector<Symbol> symbols);
    int evaluate(const PlacementContext&) const override;
    int printedPoints() const override { return pointsPerSet_; }
    std::string describe() const override { return std::to_string(pointsPerSet_) + " per " + label_; }
    std::unique_ptr<BonusStrategy> clone() const override { return std::make_unique<SymbolSetBonus>(*this); }

private:
    int pointsPerSet_;
    std::string label_;
    std::map<Symbol, int> required_;
};

class DiamondObjective final : public PatternObjective {
public:
    DiamondObjective(ObjectiveId id, Kingdom kingdom, int points = 4);
    bool matchesCardHint(const PlayableCard& card) const override { return card.kingdom() == kingdom_; }

private:
    Kingdom kingdom_;
};

class CardFactoryDecorator : public CardFactory {
public:
    explicit CardFactoryDecorator(std::unique_ptr<CardFactory> inner);

protected:
    const CardFactory& inner() const { return *inner_; }

private:
    std::unique_ptr<CardFactory> inner_;
};

class ChroniclesCardFactory final : public CardFactoryDecorator {
public:
    using CardFactoryDecorator::CardFactoryDecorator;
    CardCatalog createCatalog() const override;
};

std::unique_ptr<CardFactory> makeCardFactory(ExpansionId id);

class ObjectiveFactoryDecorator : public ObjectiveFactory {
public:
    explicit ObjectiveFactoryDecorator(std::unique_ptr<ObjectiveFactory> inner);

protected:
    const ObjectiveFactory& inner() const { return *inner_; }

private:
    std::unique_ptr<ObjectiveFactory> inner_;
};

class ChroniclesObjectiveFactory final : public ObjectiveFactoryDecorator {
public:
    using ObjectiveFactoryDecorator::ObjectiveFactoryDecorator;
    ObjectiveCatalog createCatalog() const override;
};

std::unique_ptr<ObjectiveFactory> makeObjectiveFactory(ExpansionId id);

Game createGame(ExpansionId expansion, std::vector<PlayerConfig> players, std::uint32_t seed,
                RuleConfig rules = {}, std::optional<DeckOrder> decks = std::nullopt);

}  // namespace codex::expansions
