#include "core/factory.hpp"

#include <algorithm>
#include <iterator>
#include <string_view>
#include <stdexcept>

namespace codex {
namespace {

struct Row {
    int id, kingdom;
    const char *front, *back, *center, *cost;
    int printed, effect;
};

constexpr Row rows[] = {
#include "base_cards.inc"
};
static_assert(std::size(rows) == 86);

Face decodeFace(const char* digits)
{
    Face face;
    for (auto& corner : face.corners) {
        const int code = *digits++ - '0';
        corner.visible = code != 8;
        if (code < 7) corner.symbol = static_cast<Symbol>(code);
    }
    return face;
}

std::unique_ptr<BonusStrategy> decodeBonus(const Row& row)
{
    if (row.effect == 8) return std::make_unique<FlatBonus>(row.printed);
    if (row.effect == 9) return std::make_unique<CoveredCornerBonus>(row.printed);
    if (row.effect >= 4 && row.effect <= 6) {
        return std::make_unique<VisibleSymbolBonus>(row.printed, static_cast<Symbol>(row.effect));
    }
    throw std::invalid_argument("Invalid effect code.");
}

}  // namespace

CardCatalog StandardCardFactory::createCatalog() const
{
    CardCatalog cards;
    for (const auto& row : rows) {
        auto front = decodeFace(row.front);
        auto back = decodeFace(row.back);
        const auto number = std::to_string(row.id);
        if (row.id > 80) {
            for (auto p = row.center; *p; ++p) {
                front.centerSymbols.push_back(static_cast<Symbol>(*p - '0'));
            }
            cards.add(std::make_unique<StarterCard>(row.id, "Starter " + number, front, back));
            continue;
        }
        const auto k = static_cast<Kingdom>(row.kingdom);
        back.centerSymbols.push_back(toSymbol(k));
        const std::string prefix = toString(k);
        if (row.id <= 40) {
            cards.add(std::make_unique<ResourceCard>(row.id, prefix + " Resource " + number,
                                                     k, front, back, row.printed));
        } else {
            ResourceBag cost;
            for (int i = 0; i < 4; ++i) cost.add(static_cast<Symbol>(i), row.cost[i] - '0');
            cards.add(std::make_unique<GoldCard>(row.id, prefix + " Gold " + number,
                                                 k, front, back, cost, decodeBonus(row)));
        }
    }
    return cards;
}

ObjectiveCatalog StandardObjectiveFactory::createCatalog() const
{
    ObjectiveCatalog goals;
    goals.add(std::make_unique<DiagonalObjective>(87, Kingdom::Fungi, true));
    goals.add(std::make_unique<DiagonalObjective>(88, Kingdom::Plant, false));
    goals.add(std::make_unique<DiagonalObjective>(89, Kingdom::Animal, true));
    goals.add(std::make_unique<DiagonalObjective>(90, Kingdom::Insect, false));
    goals.add(std::make_unique<LShapedObjective>(91, Kingdom::Fungi, Kingdom::Plant, Coord{1, 1}));
    goals.add(std::make_unique<LShapedObjective>(92, Kingdom::Plant, Kingdom::Insect, Coord{-1, 1}));
    goals.add(std::make_unique<LShapedObjective>(93, Kingdom::Animal, Kingdom::Fungi, Coord{1, -1}));
    goals.add(std::make_unique<LShapedObjective>(94, Kingdom::Insect, Kingdom::Animal, Coord{-1, -1}));
    goals.add(std::make_unique<SymbolCountObjective>(95, Symbol::Fungi, 3));
    goals.add(std::make_unique<SymbolCountObjective>(96, Symbol::Plant, 3));
    goals.add(std::make_unique<SymbolCountObjective>(97, Symbol::Animal, 3));
    goals.add(std::make_unique<SymbolCountObjective>(98, Symbol::Insect, 3));
    goals.add(std::make_unique<ObjectSetObjective>(99,
        std::vector<Symbol>{Symbol::Quill, Symbol::Inkwell, Symbol::Manuscript}));
    goals.add(std::make_unique<SymbolCountObjective>(100, Symbol::Manuscript, 2));
    goals.add(std::make_unique<SymbolCountObjective>(101, Symbol::Inkwell, 2));
    goals.add(std::make_unique<SymbolCountObjective>(102, Symbol::Quill, 2));
    return goals;
}

std::uint64_t catalogFingerprint(const CardCatalog& cards, const ObjectiveCatalog& objectives)
{
    std::uint64_t hash = 14695981039346656037ULL;
    auto byte = [&](unsigned char b) { hash = (hash ^ b) * 1099511628211ULL; };
    // Encode every scalar as eight little-endian bytes, independent of native widths.
    auto scalar = [&](auto value) {
        const auto bits = static_cast<std::uint64_t>(value);
        for (int shift = 0; shift < 64; shift += 8)
            byte(static_cast<unsigned char>(bits >> shift));
    };
    auto string = [&](std::string_view value) {
        scalar(value.size());
        for (unsigned char b : value) byte(b);
    };
    auto optional = [&](auto value) {
        scalar(value.has_value());
        if (value) scalar(*value);
    };

    auto ids = cards.allIds();
    std::sort(ids.begin(), ids.end());
    for (auto id : ids) {
        const auto& card = cards.at(id);
        scalar(id);
        scalar(card.category());
        optional(card.kingdom());
        for (auto side : {CardSide::Front, CardSide::Back}) {
            const auto& face = card.face(side);
            for (const auto& corner : face.corners) {
                scalar(corner.visible);
                optional(corner.symbol);
            }
            scalar(face.centerSymbols.size());
            for (auto symbol : face.centerSymbols) scalar(symbol);
            const auto& cost = card.cost(side);
            for (int i = 0; i <= static_cast<int>(Symbol::Manuscript); ++i)
                scalar(cost.count(static_cast<Symbol>(i)));
            const auto* bonus = card.bonus(side);
            scalar(bonus != nullptr);
            if (bonus) {
                scalar(bonus->printedPoints());
                string(bonus->describe());
            }
        }
    }

    auto goals = objectives.allIds();
    std::sort(goals.begin(), goals.end());
    for (auto id : goals) {
        const auto& goal = objectives.at(id);
        scalar(id);
        scalar(goal.pointsPerMatch());
        string(goal.name());
        string(goal.description());
        scalar(goal.pattern().size());
        for (const auto& [coord, kingdom] : goal.pattern()) {
            scalar(coord.x);
            scalar(coord.y);
            scalar(kingdom);
        }
    }
    return hash;
}

std::string catalogFingerprintHex(const CardCatalog& cards, const ObjectiveCatalog& objectives)
{
    auto hash = catalogFingerprint(cards, objectives);
    std::string result(16, '0');
    for (auto it = result.rbegin(); it != result.rend(); ++it) {
        *it = "0123456789abcdef"[hash & 15];
        hash >>= 4;
    }
    return result;
}

}  // namespace codex
