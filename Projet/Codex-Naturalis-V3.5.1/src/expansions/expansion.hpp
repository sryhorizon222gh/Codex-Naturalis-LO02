#pragma once

#include "core/factory.hpp"
#include "core/game.hpp"

#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace codex::expansions {

using CardDecoratorFn = std::function<std::unique_ptr<CardFactory>(std::unique_ptr<CardFactory>)>;
using ObjectiveDecoratorFn = std::function<std::unique_ptr<ObjectiveFactory>(std::unique_ptr<ObjectiveFactory>)>;

struct ExpansionDescriptor {
    std::string id;
    std::string name;
    CardDecoratorFn decorateCards;
    ObjectiveDecoratorFn decorateObjectives;
};

class ExpansionRegistry {
public:
    static ExpansionRegistry createDefault();
    void registerExpansion(ExpansionDescriptor descriptor);
    bool contains(std::string_view id) const;
    const ExpansionDescriptor& at(std::string_view id) const;
    std::vector<std::string> ids() const;
    std::unique_ptr<CardFactory> buildCardFactory(const std::vector<std::string>& expansionIds) const;
    std::unique_ptr<ObjectiveFactory> buildObjectiveFactory(const std::vector<std::string>& expansionIds) const;

private:
    std::map<std::string, ExpansionDescriptor, std::less<>> entries_;
};

enum class ExpansionId { Standard, Chronicles };
const char* toString(ExpansionId);
const char* displayName(ExpansionId);
std::optional<ExpansionId> expansionFrom(std::string_view text);

class SymbolSetBonus final : public BonusStrategy {
public:
    SymbolSetBonus(int pointsPerSet, std::string label, std::vector<Symbol> symbols);
    int evaluate(const PlacementContext&) const override;
    std::string badge() const override { return std::to_string(pointsPerSet_) + "S"; }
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
