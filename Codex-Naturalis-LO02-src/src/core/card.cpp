#include "core/card.hpp"

#include <stdexcept>

namespace codex {

int FlatBonus::evaluate(const PlacementContext&) const { return points_; }
std::string FlatBonus::describe() const { return std::to_string(points_) + " points"; }

int CoveredCornerBonus::evaluate(const PlacementContext& context) const
{
    return points_ * static_cast<int>(context.coveredCorners);
}

std::string CoveredCornerBonus::describe() const
{
    return std::to_string(points_) + " per covered corner";
}

int VisibleSymbolBonus::evaluate(const PlacementContext& context) const
{
    return context.visibleAfter ? points_ * context.visibleAfter->count(symbol_) : 0;
}

std::string VisibleSymbolBonus::describe() const
{
    return std::to_string(points_) + " per visible " + toString(symbol_);
}

Card::Card(CardId id, std::string name, Face front, Face back)
    : id_(id), name_(std::move(name)), faces_{std::move(front), std::move(back)}
{
    for (const auto& face : faces_) {
        for (const auto& corner : face.corners) {
            if (corner.symbol && (corner.isHidden() ||
                (!isKingdom(*corner.symbol) && !isObject(*corner.symbol)))) {
                throw std::invalid_argument("Invalid corner.");
            }
        }
        for (auto s : face.centerSymbols) {
            if (!isKingdom(s) && !isObject(s)) throw std::invalid_argument("Invalid center.");
        }
    }
}

const Face& Card::face(CardSide side) const
{
    return faces_.at(static_cast<std::size_t>(side));
}

const ResourceBag& Card::cost(CardSide) const
{
    static const ResourceBag empty;
    return empty;
}

PlayableCard::PlayableCard(CardId id, std::string name, Kingdom k, Face front, Face back)
    : Card(id, std::move(name), std::move(front), std::move(back)), kingdom_(k)
{
    if (!isKingdom(toSymbol(k))) throw std::invalid_argument("Invalid kingdom.");
}

ResourceCard::ResourceCard(CardId id, std::string name, Kingdom k, Face front, Face back, int points)
    : PlayableCard(id, std::move(name), k, std::move(front), std::move(back))
{
    if (points < 0) throw std::invalid_argument("Negative points.");
    if (points) bonus_.emplace(points);
}

const BonusStrategy* ResourceCard::bonus(CardSide side) const
{
    return side == CardSide::Front && bonus_ ? &*bonus_ : nullptr;
}

GoldCard::GoldCard(CardId id, std::string name, Kingdom k, Face front, Face back,
                   ResourceBag cost, std::unique_ptr<BonusStrategy> bonus)
    : PlayableCard(id, std::move(name), k, std::move(front), std::move(back)),
      cost_(std::move(cost)), bonus_(std::move(bonus))
{
    if (!bonus_ || bonus_->printedPoints() < 0) throw std::invalid_argument("Invalid gold bonus.");
}

const ResourceBag& GoldCard::cost(CardSide side) const
{
    return side == CardSide::Front ? cost_ : Card::cost(side);
}

const BonusStrategy* GoldCard::bonus(CardSide side) const
{
    return side == CardSide::Front ? bonus_.get() : nullptr;
}

CardCatalog::CardCatalog(std::vector<std::unique_ptr<Card>> entries)
{
    for (auto& entry : entries) add(std::move(entry));
}

void CardCatalog::add(std::unique_ptr<Card> entry)
{
    if (!entry || entry->id() <= 0 || entry->name().empty() || entries_.count(entry->id())) {
        throw std::invalid_argument("Missing or invalid card or duplicate ID.");
    }
    const auto id = entry->id();
    entries_.emplace(id, std::move(entry));
}

std::vector<CardId> CardCatalog::allIds() const
{
    std::vector<CardId> ids;
    for (const auto& entry : entries_) ids.push_back(entry.first);
    return ids;
}

const PlayableCard* CardCatalog::findPlayable(CardId id) const
{
    return contains(id) ? dynamic_cast<const PlayableCard*>(&at(id)) : nullptr;
}

std::vector<CardId> CardCatalog::ids(CardCategory category) const
{
    std::vector<CardId> ids;
    for (const auto& [id, card] : entries_) {
        if (card->category() == category) ids.push_back(id);
    }
    return ids;
}

}  // namespace codex
