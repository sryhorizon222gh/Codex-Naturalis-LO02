#pragma once
#include "core/scoring.hpp"
#include <QPainter>

namespace art {
using namespace canopy;
QString name(Symbol symbol,bool base=false);
QString centers(const Face&);
QString reward(const Face& face);
QString needs(const Card& card, const Face& face);
void drawCard(QPainter&, QRectF, const Card&, Side, std::bitset<4> covered = {});
void drawGoal(QPainter&, QRectF, const Goal&);
}
