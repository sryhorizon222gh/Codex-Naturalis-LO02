#pragma once

#include "core/card.hpp"

#include <bitset>
#include <iosfwd>
#include <string>
#include <string_view>
#include <vector>

namespace codex::display {

enum class Style { Color, Unicode, Ascii };

struct PlacedTile {
    Coord where;
    CardId card;
    CardSide side;
};

Style& currentStyle();
void showPattern(std::ostream& output, const std::vector<std::pair<Coord, Kingdom>>& pattern,
                 Style style = currentStyle());
bool setStyleByName(std::string_view name);

const char* styleName(Style);
void showCard(std::ostream&, const Card&);
void showCardFace(std::ostream& output, const Card& card, CardSide side, std::bitset<4> covered = {});
void showBoard2D(std::ostream& output, const CardCatalog& catalog,
                 const std::vector<PlacedTile>& orderedTiles,
                 const std::vector<Coord>& legalSpots = {},
                 Style style = currentStyle());
void showLegend(std::ostream& output, Style style = currentStyle());

}  // namespace codex::display
