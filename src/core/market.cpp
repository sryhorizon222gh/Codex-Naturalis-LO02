#include "core/market.hpp"

#include <algorithm>
#include <random>
#include <set>
#include <stdexcept>
#include <tuple>
#include <utility>

namespace canopy {

const char* sourceName(Source source)
{
    switch (source) {
        case Source::FieldA: return "Field slot A";
        case Source::FieldB: return "Field slot B";
        case Source::FieldDeck: return "Field deck";
        case Source::SurveyA: return "Survey slot A";
        case Source::SurveyB: return "Survey slot B";
        case Source::SurveyDeck: return "Survey deck";
    }
    return "Unknown source";
}

DeckOrder shuffledSupply(const Catalog& catalog, std::uint32_t seed)
{
    DeckOrder order{catalog.ids(Kind::Field), catalog.ids(Kind::Survey)};
    std::mt19937 random(seed);
    std::shuffle(order.field.begin(), order.field.end(), random);
    std::shuffle(order.survey.begin(), order.survey.end(), random);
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

Market::Market(const Catalog& catalog, DeckOrder decks)
    : rows_{{{std::move(decks.field), {}}, {std::move(decks.survey), {}}}}
{
    std::set<CardId> seen;
    for (std::size_t i = 0; i < rows_.size(); ++i) {
        auto& row = rows_[i];
        const auto kind = i == 0 ? Kind::Field : Kind::Survey;
        for (const auto card : row.deck) {
            if (catalog.at(card).kind != kind || !seen.insert(card).second) {
                throw std::invalid_argument("A deck contains a duplicate or incorrect card.");
            }
        }
        for (auto& slot : row.slots) {
            slot = takeTop(row.deck);
        }
    }
}

bool Market::canDraw(Source source) const
{
    const auto index = static_cast<std::size_t>(source);
    if (index >= drawSources.size()) {
        return false;
    }
    const auto& row = rows_[index / 3];
    return index % 3 == 2 ? !row.deck.empty() : row.slots[index % 3].has_value();
}

bool Market::canDraw() const
{
    return std::any_of(drawSources.begin(), drawSources.end(), [&](Source source) {
        return canDraw(source);
    });
}

std::optional<Symbol> Market::topKingdom(const Catalog& catalog,Kind kind) const
{
    if (kind!=Kind::Field && kind!=Kind::Survey) return std::nullopt;
    const auto& deck=rows_[kind==Kind::Field?0:1].deck;
    if(deck.empty()) return std::nullopt;
    return catalog.at(deck.back()).habitat;
}

bool Market::decksEmpty() const
{
    return rows_[0].deck.empty() && rows_[1].deck.empty();
}

std::size_t Market::deckSize(Kind kind) const
{
    if (kind == Kind::Base) {
        return 0;
    }
    return rows_[kind == Kind::Field ? 0 : 1].deck.size();
}

std::optional<CardId> Market::visible(Source source) const
{
    const auto index = static_cast<std::size_t>(source);
    if (index >= drawSources.size() || index % 3 == 2) {
        return std::nullopt;
    }
    return rows_[index / 3].slots[index % 3];
}

std::optional<CardId> Market::draw(Source source)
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

std::optional<Source> chooseRivalDraw(const Catalog& catalog, const Market& market,
                                      const Rival& rival)
{
    std::optional<Source> best;
    std::tuple<int, bool> bestPreference{};
    for (const auto source : drawSources) {
        const auto visible = market.visible(source);
        if (!visible) {
            continue;
        }
        const auto& card = catalog.at(*visible);
        const auto habitat = static_cast<std::size_t>(card.habitat);
        const auto preference = std::make_tuple(rival.habitatVisits.at(habitat),
                                                card.kind != Kind::Survey);
        if (!best || preference < bestPreference) {
            bestPreference = preference;
            best = source;
        }
    }
    if (best && std::get<0>(bestPreference) < 2) {
        return best;
    }

    for (const auto source : {Source::FieldDeck, Source::SurveyDeck}) {
        if (market.canDraw(source)) {
            return source;
        }
    }
    return best;
}

}  // namespace canopy
