#pragma once

#include "core/card.hpp"

#include <cstdint>
#include <optional>
#include <vector>

namespace codex {

enum class DrawSource { ResourceA, ResourceB, ResourceDeck, GoldA, GoldB, GoldDeck };

inline constexpr std::array<DrawSource, 6> kAllDrawSources{
    DrawSource::ResourceA, DrawSource::ResourceB, DrawSource::ResourceDeck,
    DrawSource::GoldA, DrawSource::GoldB, DrawSource::GoldDeck
};

const char* toString(DrawSource source);

struct DeckOrder {
    std::vector<CardId> resource;
    std::vector<CardId> gold;
};

DeckOrder shuffledDeckOrder(const CardCatalog& catalog, std::uint32_t seed);

class Market {
public:
    using Display = std::array<std::optional<CardId>, kAllDrawSources.size()>;
    static Market displayOnly(const Display&);
    static void validate(const CardCatalog&, const DeckOrder&);
    Market(const CardCatalog& catalog, DeckOrder decks);
    bool canDraw(DrawSource source) const;
    bool canDrawAny() const;
    bool decksEmpty() const;
    std::optional<Kingdom> topKingdom(const CardCatalog&, CardCategory) const;
    std::size_t deckSize(CardCategory kind) const;
    std::optional<CardId> visible(DrawSource source) const;
    std::optional<CardId> draw(DrawSource source);

private:
    Market() = default;
    friend class GameStateValidator;
    struct Row {
        std::vector<CardId> deck;
        std::array<std::optional<CardId>, 2> slots{};
    };
    std::array<Row, 2> rows_;
};

}  // namespace codex
