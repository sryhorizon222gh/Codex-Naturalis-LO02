#pragma once

#include "core/types.hpp"

#include <memory>

namespace codex {

struct Face {
    std::array<Corner, 4> corners{};
    std::vector<Symbol> centerSymbols;
};

struct PlacementContext {
    std::size_t coveredCorners = 0;
    const ResourceBag* visibleAfter = nullptr;
};

class BonusStrategy {
public:
    virtual ~BonusStrategy() = default;
    virtual int evaluate(const PlacementContext&) const = 0;
    virtual int printedPoints() const = 0;
    virtual std::string describe() const = 0;
    virtual std::string badge() const { return std::to_string(printedPoints()); }
    virtual std::unique_ptr<BonusStrategy> clone() const = 0;
};

class FlatBonus final : public BonusStrategy {
public:
    explicit FlatBonus(int points) : points_(points) {}
    int evaluate(const PlacementContext&) const override;
    int printedPoints() const override { return points_; }
    std::string describe() const override;
    std::unique_ptr<BonusStrategy> clone() const override
    {
        return std::make_unique<FlatBonus>(*this);
    }

private:
    int points_;
};

class CoveredCornerBonus final : public BonusStrategy {
public:
    std::string badge() const override { return std::to_string(points_) + "C"; }
    explicit CoveredCornerBonus(int points) : points_(points) {}
    int evaluate(const PlacementContext&) const override;
    int printedPoints() const override { return points_; }
    std::string describe() const override;
    std::unique_ptr<BonusStrategy> clone() const override
    {
        return std::make_unique<CoveredCornerBonus>(*this);
    }

private:
    int points_;
};

class VisibleSymbolBonus final : public BonusStrategy {
public:
    std::string badge() const override { return std::to_string(points_) + symbolGlyph(symbol_); }
    explicit VisibleSymbolBonus(int points, Symbol symbol) : points_(points), symbol_(symbol) {}
    int evaluate(const PlacementContext&) const override;
    int printedPoints() const override { return points_; }
    std::string describe() const override;
    std::unique_ptr<BonusStrategy> clone() const override
    {
        return std::make_unique<VisibleSymbolBonus>(*this);
    }

private:
    int points_;
    Symbol symbol_;
};

enum class CardCategory { Starter, Resource, Gold };

class Card {
public:
    Card(CardId, std::string, Face front, Face back);
    virtual ~Card() = default;
    Card(const Card&) = delete;
    Card& operator=(const Card&) = delete;

    CardId id() const { return id_; }
    const std::string& name() const { return name_; }
    const Face& face(CardSide) const;
    virtual CardCategory category() const = 0;
    virtual std::optional<Kingdom> kingdom() const = 0;
    virtual const ResourceBag& cost(CardSide) const;
    virtual const BonusStrategy* bonus(CardSide) const { return nullptr; }

private:
    CardId id_;
    std::string name_;
    std::array<Face, 2> faces_;
};

class StarterCard final : public Card {
public:
    using Card::Card;
    CardCategory category() const override { return CardCategory::Starter; }
    std::optional<Kingdom> kingdom() const override { return std::nullopt; }
};

class PlayableCard : public Card {
public:
    PlayableCard(CardId, std::string, Kingdom, Face front, Face back);
    std::optional<Kingdom> kingdom() const override { return kingdom_; }

private:
    Kingdom kingdom_;
};

class ResourceCard final : public PlayableCard {
public:
    ResourceCard(CardId, std::string, Kingdom, Face front, Face back, int points = 0);
    CardCategory category() const override { return CardCategory::Resource; }
    const BonusStrategy* bonus(CardSide) const override;

private:
    std::optional<FlatBonus> bonus_;
};

class GoldCard final : public PlayableCard {
public:
    GoldCard(CardId, std::string, Kingdom, Face front, Face back,
             ResourceBag, std::unique_ptr<BonusStrategy>);
    CardCategory category() const override { return CardCategory::Gold; }
    const ResourceBag& cost(CardSide) const override;
    const BonusStrategy* bonus(CardSide) const override;

private:
    ResourceBag cost_;
    std::unique_ptr<BonusStrategy> bonus_;
};

class CardCatalog {
public:
    CardCatalog() = default;
    explicit CardCatalog(std::vector<std::unique_ptr<Card>> entries);
    CardCatalog(CardCatalog&&) = default;
    CardCatalog& operator=(CardCatalog&&) = default;
    void add(std::unique_ptr<Card> entry);
    const Card& at(CardId id) const { return *entries_.at(id); }
    std::vector<CardId> allIds() const;
    std::size_t size() const { return entries_.size(); }
    bool contains(CardId id) const { return entries_.count(id) != 0; }
    const PlayableCard* findPlayable(CardId) const;
    std::vector<CardId> ids(CardCategory) const;

private:
    std::map<CardId, std::unique_ptr<Card>> entries_;
};

}  // namespace codex
