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
    if ((side != Side::Front && side != Side::Back) || !tiles_.empty() || catalog.at(card).kind != Kind::Base) {
        throw std::logic_error("A board starts once with a camp card.");
    }
    tiles_.emplace(Coord{0, 0}, Tile{card, side, {}});
}

Placement Board::inspect(const Catalog& catalog, CardId id, Side side, Coord where) const
{
    if (side != Side::Front && side != Side::Back) {
        return {"Unknown card side.", {}, 0};
    }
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
        if ((!face.base && face.ports[direction] == Symbol::Closed) ||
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
    const auto symbols = visible(catalog);
    for (std::size_t i=0; i<face.cost.size(); ++i)
        if (symbols[i]<face.cost[i]) return {"Not enough visible kingdom resources.", {}, 0};
    if (face.nativeNeeded != 0 || face.nextNeeded != 0) {
        if (count(symbols, card.habitat) < face.nativeNeeded ||
            count(symbols, nextHabitat(card.habitat)) < face.nextNeeded) {
            return {"This survey needs more visible habitat symbols.", {}, 0};
        }
    }

    // Requirements use the old board. Bonuses use the projected board.
    result.after = symbols;
    for (const auto& [coord, corner] : result.covered) {
        const auto& tile = tiles_.at(coord);
        const auto lost = catalog.at(tile.card).face(tile.side).ports[corner];
        const auto index = static_cast<std::size_t>(lost);
        if (index < result.after.size()) {
            --result.after[index];
        }
    }
    for (auto s:face.centers()) addVisible(result.after,s);
    for (const auto port : face.ports) {
        addVisible(result.after, port);
    }
    result.points = face.points;
    // In the base deck the printed number is a multiplier, not an extra award.
    if (face.base && face.bonus == Bonus::Corners) {
        result.points *= static_cast<int>(result.covered.size());
    } else if (face.base && face.bonus == Bonus::Evidence) {
        result.points *= count(result.after,face.evidence);
    } else if (face.bonus == Bonus::Corners) {
        result.points += static_cast<int>(result.covered.size());
    } else if (face.bonus == Bonus::HabitatVariety) {
        result.points += static_cast<int>(neighboringHabitats.size());
    } else if (face.bonus == Bonus::Evidence) {
        result.points += std::min(3, count(result.after, face.evidence));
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

std::vector<std::pair<Coord, Placement>> Board::previews(const Catalog& catalog, CardId card, Side side) const
{
    std::set<Coord> candidates;
    for (const auto& placed : tiles_) {
        for (const auto corner : corners) {
            candidates.insert(add(placed.first, corner));
        }
    }
    std::vector<std::pair<Coord, Placement>> valid;
    for (const auto candidate : candidates) {
        if (auto placement = inspect(catalog, card, side, candidate)) {
            valid.emplace_back(candidate, std::move(placement));
        }
    }
    return valid;
}

std::vector<Coord> Board::legalPositions(const Catalog& catalog, CardId card, Side side) const
{
    std::vector<Coord> positions;
    for (const auto& preview : previews(catalog, card, side)) {
        positions.push_back(preview.first);
    }
    return positions;
}

Counts Board::visible(const Catalog& catalog) const
{
    Counts symbols{};
    for (const auto& placed : tiles_) {
        const auto& tile = placed.second;
        const auto& face = catalog.at(tile.card).face(tile.side);
        for (auto s:face.centers()) addVisible(symbols,s);
        for (std::size_t i = 0; i < corners.size(); ++i) {
            if (!tile.covered.test(i)) {
                addVisible(symbols, face.ports[i]);
            }
        }
    }
    return symbols;
}

}  // namespace canopy
