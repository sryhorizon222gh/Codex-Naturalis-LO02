#pragma once

#include "core/cards.hpp"

#include <bitset>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace canopy {

struct Tile {
    CardId card;
    Side side;
    std::bitset<4> covered;
};

struct Placement {
    std::string error;
    std::vector<std::pair<Coord, std::size_t>> covered;
    int points = 0;

    explicit operator bool() const { return error.empty(); }
};

class Board {
public:
    void start(const Catalog& catalog, CardId card, Side side);
    Placement inspect(const Catalog& catalog, CardId card, Side side, Coord where) const;
    Placement place(const Catalog& catalog, CardId card, Side side, Coord where);
    std::vector<Coord> legalPositions(const Catalog& catalog, CardId card, Side side) const;
    Counts visible(const Catalog& catalog) const;

    const std::map<Coord, Tile>& tiles() const { return tiles_; }

private:
    std::map<Coord, Tile> tiles_;
};

}  // namespace canopy
