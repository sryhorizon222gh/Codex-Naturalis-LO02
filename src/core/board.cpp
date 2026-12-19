#include "core/board.hpp"

#include <algorithm>
#include <set>
#include <stdexcept>

namespace codex {

namespace {

Coord add(Coord a, Coord b)
{
    return {a.x + b.x, a.y + b.y};
}

void addFace(ResourceBag& bag, const Face& face, std::bitset<4> covered = {})
{
    for (auto s : face.centerSymbols) bag.add(s);
    for (std::size_t i = 0; i < face.corners.size(); ++i) {
        if (!covered[i] && face.corners[i].symbol) bag.add(*face.corners[i].symbol);
    }
}

}  // namespace

const PlacedCard* Board::find(Coord where) const
{
    const auto it = tiles_.find(where);
    return it == tiles_.end() ? nullptr : &it->second;
}

ActionResult Board::placeStarter(const CardCatalog& catalog, CardId id, CardSide side)
{
    if (!empty() || (side != CardSide::Front && side != CardSide::Back) ||
        !catalog.contains(id) || !dynamic_cast<const StarterCard*>(&catalog.at(id))) {
        return ActionResult::fail("A board starts once with a starter card.");
    }
    tiles_.emplace(Coord{}, PlacedCard{{}, id, side, {}});
    return ActionResult::ok(id);
}

PlacementPreview Board::inspect(const CardCatalog& catalog, CardId id, CardSide side, Coord where) const
{
    if (side != CardSide::Front && side != CardSide::Back) {
        return {"Unknown card side.", {}, 0, {}};
    }
    if (where.x < -kBoardLimit || where.x > kBoardLimit ||
        where.y < -kBoardLimit || where.y > kBoardLimit) {
        return {"That coordinate is beyond the map.", {}, 0, {}};
    }
    if (tiles_.find(where) != tiles_.end()) {
        return {"That coordinate is occupied.", {}, 0, {}};
    }

    const auto* card = catalog.findPlayable(id);
    if (!card) return {"Choose a playable card.", {}, 0, {}};
    PlacementPreview result;
    for (std::size_t direction = 0; direction < kCornerOffsets.size(); ++direction) {
        const Coord neighbor = add(where, kCornerOffsets[direction]);
        const auto found = tiles_.find(neighbor);
        if (found == tiles_.end()) {
            continue;
        }
        const auto& tile = found->second;
        const auto& oldCard = catalog.at(tile.cardId);
        const auto oldPort = (direction + 2) % kCornerOffsets.size();
        if (oldCard.face(tile.side).corners[oldPort].isHidden() ||
            tile.covered.test(oldPort)) {
            return {"A touching corner is hidden or covered.", {}, 0, {}};
        }
        result.covered.emplace_back(neighbor, oldPort);
    }

    if (result.covered.empty()) {
        return {"Connect to at least one diagonal corner.", {}, 0, {}};
    }
    // Requirements use the old board. Bonuses use the projected board.
    result.visibleAfter = visibleCounts(catalog);
    if (!result.visibleAfter.contains(card->cost(side))) {
        return {"Not enough visible kingdom resources.", {}, 0, {}};
    }
    for (const auto& [coord, corner] : result.covered) {
        const auto& tile = tiles_.at(coord);
        const auto lost = catalog.at(tile.cardId).face(tile.side).corners[corner].symbol;
        if (lost) result.visibleAfter.remove(*lost);
    }
    addFace(result.visibleAfter, card->face(side));
    if (const auto* bonus = card->bonus(side)) {
        result.points = bonus->evaluate({result.covered.size(), &result.visibleAfter});
    }
    return result;
}

PlacementPreview Board::place(const CardCatalog& catalog, CardId card, CardSide side, Coord where)
{
    auto result = inspect(catalog, card, side, where);
    if (!result) {
        return result;
    }
    tiles_.emplace(where, PlacedCard{where, card, side, {}});
    for (const auto& entry : result.covered) {
        tiles_.at(entry.first).covered.set(entry.second);
    }
    return result;
}

std::vector<std::pair<Coord, PlacementPreview>> Board::previews(const CardCatalog& catalog, CardId card, CardSide side) const
{
    std::set<Coord> candidates;
    for (const auto& placed : tiles_) {
        for (const auto corner : kCornerOffsets) {
            candidates.insert(add(placed.first, corner));
        }
    }
    std::vector<std::pair<Coord, PlacementPreview>> valid;
    for (const auto candidate : candidates) {
        if (auto placement = inspect(catalog, card, side, candidate)) {
            valid.emplace_back(candidate, std::move(placement));
        }
    }
    return valid;
}

std::vector<Coord> Board::legalPositions(const CardCatalog& catalog, CardId card, CardSide side) const
{
    std::vector<Coord> positions;
    for (const auto& preview : previews(catalog, card, side)) {
        positions.push_back(preview.first);
    }
    return positions;
}

ResourceBag Board::visibleCounts(const CardCatalog& catalog) const
{
    ResourceBag result;
    for (const auto& tile : *this) {
        addFace(result, catalog.at(tile.cardId).face(tile.side), tile.covered);
    }
    return result;
}

}  // namespace codex
