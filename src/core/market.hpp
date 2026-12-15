#pragma once

#include "core/cards.hpp"

#include <cstdint>
#include <optional>
#include <vector>

namespace canopy {

enum class Source { FieldA, FieldB, FieldDeck, SurveyA, SurveyB, SurveyDeck };

inline constexpr std::array<Source, 6> drawSources{
    Source::FieldA, Source::FieldB, Source::FieldDeck,
    Source::SurveyA, Source::SurveyB, Source::SurveyDeck
};

const char* sourceName(Source source);

struct DeckOrder {
    std::vector<CardId> field;
    std::vector<CardId> survey;
};

DeckOrder shuffledSupply(const Catalog& catalog, std::uint32_t seed);

class Market {
public:
    Market(const Catalog& catalog, DeckOrder decks);
    bool canDraw(Source source) const;
    bool canDraw() const;
    bool decksEmpty() const;
    std::optional<Symbol> topKingdom(const Catalog&,Kind) const;
    std::size_t deckSize(Kind kind) const;
    std::optional<CardId> visible(Source source) const;
    std::optional<CardId> draw(Source source);

private:
    struct Row {
        std::vector<CardId> deck;
        std::array<std::optional<CardId>, 2> slots{};
    };
    std::array<Row, 2> rows_;
};

struct Rival {
    int points = 0;
    int diversityPoints = 0;
    std::array<int, 4> habitatVisits{};
    std::vector<CardId> drafted;
};

std::optional<Source> chooseRivalDraw(const Catalog& catalog, const Market& market,
                                      const Rival& rival);

}  // namespace canopy
