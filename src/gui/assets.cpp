#include "assets.hpp"
#include <QHash>

namespace art {
namespace {

QPixmap loadCached(const QString& path)
{
    static QHash<QString, QPixmap> cache;
    auto it = cache.find(path);
    if (it != cache.end()) return it.value();
    QPixmap pix(path);
    cache.insert(path, pix);
    return pix;
}

const char* kingdomSlug(canopy::Symbol s)
{
    switch (s) {
    case canopy::Symbol::Fern: return "plant";
    case canopy::Symbol::Rain: return "animal";
    case canopy::Symbol::Clay: return "fungi";
    case canopy::Symbol::Wind: return "insect";
    default: return nullptr;
    }
}

}  // namespace

QPixmap cardPixmap(const canopy::Card& card, canopy::Side side)
{
    if (side == canopy::Side::Front) {
        return loadCached(QStringLiteral(":/assets/cards/card%1Front.jpg").arg(card.id));
    }
    if (card.kind == canopy::Kind::Base) {
        return loadCached(QStringLiteral(":/assets/cards/card%1Back.jpg").arg(card.id));
    }
    return deckBackPixmap(card.kind, card.habitat);
}

QPixmap deckBackPixmap(canopy::Kind kind, canopy::Symbol kingdom)
{
    const char* slug = kingdomSlug(kingdom);
    if (!slug) return {};
    const char* suffix = kind == canopy::Kind::Survey ? "GoldBack.jpg" : "ResourceBack.jpg";
    return loadCached(QStringLiteral(":/assets/cards/%1%2").arg(slug, suffix));
}

QPixmap goalPixmap(const canopy::Goal& goal)
{
    const auto& table = canopy::baseGoals();
    for (std::size_t i = 0; i < table.size(); ++i) {
        if (&table[i] == &goal || table[i].name == goal.name) {
            return loadCached(QStringLiteral(":/assets/cards/card%1Front.jpg").arg(87 + static_cast<int>(i)));
        }
    }
    return {};
}

QPixmap goalBackPixmap()
{
    return loadCached(QStringLiteral(":/assets/cards/objectiveBack.jpg"));
}

QPixmap symbolIcon(canopy::Symbol symbol)
{
    static constexpr const char* files[]{
        "plant_icon.png", "animal_icon.png", "fungi_icon.png", "insect_icon.png",
        "feather_icon.png", "potion_icon.png", "scroll_icon.png"
    };
    const int idx = static_cast<int>(symbol);
    if (idx < 0 || idx >= 7) return {};
    return loadCached(QStringLiteral(":/assets/icons/%1").arg(files[idx]));
}

QPixmap tokenPixmap(int colorIndex)
{
    static constexpr const char* files[]{
        "redToken.png", "blueToken.png", "greenToken.png", "yellowToken.png", "blackToken.png"
    };
    if (colorIndex < 0 || colorIndex >= 5) return {};
    return loadCached(QStringLiteral(":/assets/tokens/%1").arg(files[colorIndex]));
}

QPixmap uiPixmap(const QString& name)
{
    return loadCached(QStringLiteral(":/assets/ui/%1").arg(name));
}

QPixmap iconPixmap(const QString& name)
{
    return loadCached(QStringLiteral(":/assets/icons/%1").arg(name));
}

QPixmap confettiPixmap(int index)
{
    static constexpr const char* files[]{
        "blue_Confetti.png", "green_Confetti.png", "light_blue_Confetti.png",
        "light_green_Confetti.png", "magenta_Confetti.png", "orange_Confetti.png",
        "pink_Confetti.png", "purple_Confetti.png", "red_Confetti.png", "yellow_Confetti.png"
    };
    if (index < 0) return {};
    return loadCached(QStringLiteral(":/assets/confetti/%1").arg(files[index % 10]));
}

}  // namespace art
