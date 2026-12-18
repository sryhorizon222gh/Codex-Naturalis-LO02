#pragma once

#include "core/card.hpp"

#include <bitset>
#include <iterator>

namespace codex {

struct PlacedCard {
    Coord coord{};
    CardId cardId = 0;
    CardSide side = CardSide::Front;
    std::bitset<4> covered{};
};

struct PlacementPreview {
    std::string error;
    std::vector<std::pair<Coord, std::size_t>> covered;
    int points = 0;
    ResourceBag visibleAfter;
    explicit operator bool() const { return error.empty(); }
};

class Board {
    using Tiles = std::map<Coord, PlacedCard>;

public:
    static constexpr int kBoardLimit = 64;

    class ConstIterator {
    public:
        using iterator_category = std::forward_iterator_tag;
        using value_type = PlacedCard;
        using difference_type = std::ptrdiff_t;
        using pointer = const PlacedCard*;
        using reference = const PlacedCard&;

        ConstIterator() = default;
        explicit ConstIterator(Tiles::const_iterator it) : it_(it) {}
        reference operator*() const { return it_->second; }
        pointer operator->() const { return &it_->second; }
        ConstIterator& operator++() { ++it_; return *this; }
        ConstIterator operator++(int) { auto old = *this; ++it_; return old; }
        bool operator==(ConstIterator other) const { return it_ == other.it_; }
        bool operator!=(ConstIterator other) const { return !(*this == other); }

    private:
        Tiles::const_iterator it_{};
    };

    ConstIterator begin() const { return ConstIterator(tiles_.begin()); }
    ConstIterator end() const { return ConstIterator(tiles_.end()); }
    ConstIterator cbegin() const { return begin(); }
    ConstIterator cend() const { return end(); }
    bool empty() const { return tiles_.empty(); }
    std::size_t size() const { return tiles_.size(); }
    const PlacedCard* find(Coord) const;
    const Tiles& tiles() const { return tiles_; }

    ActionResult placeStarter(const CardCatalog&, CardId, CardSide);
    PlacementPreview inspect(const CardCatalog&, CardId, CardSide, Coord) const;
    PlacementPreview place(const CardCatalog&, CardId, CardSide, Coord);
    std::vector<std::pair<Coord, PlacementPreview>> previews(const CardCatalog&, CardId, CardSide) const;
    std::vector<Coord> legalPositions(const CardCatalog&, CardId, CardSide) const;
    ResourceBag visibleCounts(const CardCatalog&) const;

private:
    Tiles tiles_;
};

}  // namespace codex
