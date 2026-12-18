#pragma once

#include "core/scoring.hpp"
#include <QPixmap>
#include <QString>

namespace art {

QPixmap cardPixmap(const canopy::Card& card, canopy::Side side);
QPixmap deckBackPixmap(canopy::Kind kind, canopy::Symbol kingdom);
QPixmap goalPixmap(const canopy::Goal& goal);
QPixmap goalBackPixmap();
QPixmap symbolIcon(canopy::Symbol symbol);
QPixmap tokenPixmap(int colorIndex);
QPixmap uiPixmap(const QString& name);
QPixmap iconPixmap(const QString& name);
QPixmap confettiPixmap(int index);

}  // namespace art
