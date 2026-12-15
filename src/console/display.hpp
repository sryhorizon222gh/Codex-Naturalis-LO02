#pragma once

#include "core/cards.hpp"

#include <bitset>
#include <iosfwd>

namespace canopy::display {

void showFace(std::ostream& output, const Card& card, Side side, std::bitset<4> covered = {});
void showGoal(std::ostream& output, std::size_t id, bool solo = false, bool base = false);

}  // namespace canopy::display
