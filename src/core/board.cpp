#include "core/board.hpp"

#include <algorithm>
#include <set>
#include <stdexcept>

namespace canopy {

namespace {

Coord add(Coord a, Coord b)
{
    return {a.x + b.x, a.y + b.y};
}

constexpr int boardLimit = 64;

void addVisible(Counts& counts, Symbol symbol)
{
    const auto index = static_cast<std::size_t>(symbol);
    if (index < counts.size()) {
        ++counts[index];
    }
}

}  // namespace

void Board::start(const Catalog& catalog, CardId card, Side side)
{
    if (!tiles_.empty() || catalog.at(card).kind != Kind::Base) {
        throw std::logic_error("A board starts once with a camp card.");
    }
    tiles_.emplace(Coord{0, 0}, Tile{card, side, {}});
}

Placement Board::inspect(const Catalog& catalog, CardId id, Side side, Coord where) const
{
    if (where.x < -boardLimit || where.x > boardLimit ||
        where.y < -boardLimit || where.y > boardLimit) {
        return {"That coordinate is beyond the map.", {}, 0};
    }
    if (tiles_.find(where) != tiles_.end()) {
        return {"That coordinate is occupied.", {}, 0};
    }

    const auto& card = catalog.at(id);
    if (card.kind == Kind::Base) {
        return {"Camp cards can only be used during setup.", {}, 0};
    }
    const auto& face = card.face(side);
    Placement result;
    std::set<Symbol> neighboringHabitats;
    for (std::size_t direction = 0; direction < corners.size(); ++direction) {
        const Coord neighbor = add(where, corners[direction]);
        const auto found = tiles_.find(neighbor);
        if (found == tiles_.end()) {
            continue;
        }
        const auto& tile = found->second;
        const auto& oldCard = catalog.at(tile.card);
        const auto oldPort = (direction + 2) % corners.size();
        if (face.ports[direction] == Symbol::Closed ||
            oldCard.face(tile.side).ports[oldPort] == Symbol::Closed ||
            tile.covered.test(oldPort)) {
            return {"A touching corner is closed or covered.", {}, 0};
        }
        result.covered.emplace_back(neighbor, oldPort);
        neighboringHabitats.insert(oldCard.habitat);
    }

    if (result.covered.empty()) {
        return {"Connect to at least one diagonal corner.", {}, 0};
    }
    if (face.nativeNeeded != 0 || face.nextNeeded != 0) {
        const auto symbols = visible(catalog);
        if (count(symbols, card.habitat) < face.nativeNeeded ||
            count(symbols, nextHabitat(card.habitat)) < face.nextNeeded) {
            return {"This survey needs more visible habitat symbols.", {}, 0};
        }
    }

    result.points = face.points;
    if (face.bonus == Bonus::HabitatVariety) {
        result.points += static_cast<int>(neighboringHabitats.size());
    }
    if (face.bonus == Bonus::Evidence) {
        int evidence = count(visible(catalog), face.evidence);
        for (const auto& entry : result.covered) {
            const auto& tile = tiles_.at(entry.first);
            if (catalog.at(tile.card).face(tile.side).ports[entry.second] == face.evidence) {
                --evidence;
            }
        }
        evidence += face.center == face.evidence ? 1 : 0;
        evidence += static_cast<int>(std::count(face.ports.begin(), face.ports.end(),
                                                face.evidence));
        result.points += std::min(3, evidence);
    }
    return result;
}

Placement Board::place(const Catalog& catalog, CardId card, Side side, Coord where)
{
    auto result = inspect(catalog, card, side, where);
    if (!result) {
        return result;
    }
    tiles_.emplace(where, Tile{card, side, {}});
    for (const auto& entry : result.covered) {
        tiles_.at(entry.first).covered.set(entry.second);
    }
    return result;
}

std::vector<Coord> Board::legalPositions(const Catalog& catalog, CardId card, Side side) const
{
    std::set<Coord> candidates;
    for (const auto& placed : tiles_) {
        for (const auto corner : corners) {
            candidates.insert(add(placed.first, corner));
        }
    }
    std::vector<Coord> valid;
    for (const auto candidate : candidates) {
        if (inspect(catalog, card, side, candidate)) {
            valid.push_back(candidate);
        }
    }
    return valid;
}

Counts Board::visible(const Catalog& catalog) const
{
    Counts symbols{};
    for (const auto& placed : tiles_) {
        const auto& tile = placed.second;
        const auto& face = catalog.at(tile.card).face(tile.side);
        addVisible(symbols, face.center);
        for (std::size_t i = 0; i < corners.size(); ++i) {
            if (!tile.covered.test(i)) {
                addVisible(symbols, face.ports[i]);
            }
        }
    }
    return symbols;
}

}  // namespace canopy
