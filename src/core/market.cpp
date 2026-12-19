#include "core/market.hpp"

#include <algorithm>
#include <random>
#include <set>
#include <stdexcept>
#include <utility>

namespace codex {

const char* toString(DrawSource source)
{
    switch (source) {
        case DrawSource::ResourceA: return "Resource slot A";
        case DrawSource::ResourceB: return "Resource slot B";
        case DrawSource::ResourceDeck: return "Resource deck";
        case DrawSource::GoldA: return "Gold slot A";
        case DrawSource::GoldB: return "Gold slot B";
        case DrawSource::GoldDeck: return "Gold deck";
    }
    return "Unknown source";
}

DeckOrder shuffledDeckOrder(const CardCatalog& catalog, std::uint32_t seed)
{
    DeckOrder order{catalog.ids(CardCategory::Resource), catalog.ids(CardCategory::Gold)};
    std::mt19937 random(seed);
    portableShuffle(order.resource, random);
    portableShuffle(order.gold, random);
    return order;
}

namespace {

std::optional<CardId> takeTop(std::vector<CardId>& deck)
{
    if (deck.empty()) {
        return std::nullopt;
    }
    const auto card = deck.back();
    deck.pop_back();
    return card;
}

}  // namespace

Market Market::displayOnly(const Display& slots)
{
    Market result;
    for (std::size_t row = 0; row < result.rows_.size(); ++row)
        for (std::size_t i = 0; i < result.rows_[row].slots.size(); ++i)
            result.rows_[row].slots[i] = slots[row * 3 + i];
    return result;
}

void Market::validate(const CardCatalog& catalog, const DeckOrder& decks)
{
    std::set<CardId> seen;
    const auto check = [&](const auto& deck, CardCategory category) {
        for (auto id : deck) {
            if (!catalog.contains(id) || catalog.at(id).category() != category || !seen.insert(id).second) {
                throw std::invalid_argument("A deck contains a duplicate or incorrect card.");
            }
        }
    };
    check(decks.resource, CardCategory::Resource);
    check(decks.gold, CardCategory::Gold);
}

Market::Market(const CardCatalog& catalog, DeckOrder decks)
{
    validate(catalog, decks);
    rows_[0].deck = std::move(decks.resource);
    rows_[1].deck = std::move(decks.gold);
    for (auto& row : rows_) {
        for (auto& slot : row.slots) {
            slot = takeTop(row.deck);
        }
    }
}

bool Market::canDraw(DrawSource source) const
{
    const auto index = static_cast<std::size_t>(source);
    if (index >= kAllDrawSources.size()) {
        return false;
    }
    const auto& row = rows_[index / 3];
    return index % 3 == 2 ? !row.deck.empty() : row.slots[index % 3].has_value();
}

bool Market::canDrawAny() const
{
    return std::any_of(kAllDrawSources.begin(), kAllDrawSources.end(), [&](DrawSource source) {
        return canDraw(source);
    });
}

std::optional<Kingdom> Market::topKingdom(const CardCatalog& catalog, CardCategory kind) const
{
    if (kind != CardCategory::Resource && kind != CardCategory::Gold) return std::nullopt;
    const auto& deck = rows_[kind == CardCategory::Resource ? 0 : 1].deck;
    if (deck.empty()) return std::nullopt;
    return catalog.at(deck.back()).kingdom();
}

bool Market::decksEmpty() const
{
    return rows_[0].deck.empty() && rows_[1].deck.empty();
}

std::size_t Market::deckSize(CardCategory kind) const
{
    if (kind == CardCategory::Starter) {
        return 0;
    }
    return rows_[kind == CardCategory::Resource ? 0 : 1].deck.size();
}

std::optional<CardId> Market::visible(DrawSource source) const
{
    const auto index = static_cast<std::size_t>(source);
    if (index >= kAllDrawSources.size() || index % 3 == 2) {
        return std::nullopt;
    }
    return rows_[index / 3].slots[index % 3];
}

std::optional<CardId> Market::draw(DrawSource source)
{
    if (!canDraw(source)) {
        return std::nullopt;
    }

    const auto index = static_cast<std::size_t>(source);
    auto& row = rows_[index / 3];
    if (index % 3 == 2) {
        return takeTop(row.deck);
    }
    auto& slot = row.slots[index % 3];
    const auto chosen = slot;
    slot = takeTop(row.deck);
    return chosen;
}

}  // namespace codex
