#pragma once

#include "core/cards.hpp"

#include <bitset>
#include <iosfwd>
#include <string>
#include <vector>

namespace canopy::display {

enum class Style { Ascii, Unicode, Color };

struct PlacedTile {
    Coord where;
    CardId card;
    Side side;
};

Style& currentStyle();
bool setStyleByName(const std::string& name);

void showFace(std::ostream& output, const Card& card, Side side, std::bitset<4> covered = {});
void showGoal(std::ostream& output, std::size_t id);
void showBoard2D(std::ostream& output, const Catalog& catalog,
                 const std::vector<PlacedTile>& orderedTiles,
                 const std::vector<Coord>& legalSpots = {},
                 Style style = currentStyle());
void showLegend(std::ostream& output, Style style = currentStyle());

}  // namespace canopy::display
