#include "core/board.hpp"

#include <algorithm>
#include <cstdlib>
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

PlacementPreview Board::geometry(const CardCatalog& catalog, Coord where) const
{
    if (where.x < -kBoardLimit || where.x > kBoardLimit ||
        where.y < -kBoardLimit || where.y > kBoardLimit) {
        return {"That coordinate is beyond the map.", {}, 0, {}};
    }
    if (tiles_.find(where) != tiles_.end()) {
        return {"That coordinate is occupied.", {}, 0, {}};
    }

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
    return result;
}

namespace {

// Cost has already been checked against the old board. Bonuses see the new symbols.
void project(PlacementPreview& result, const Board& board, const CardCatalog& catalog,
             const PlayableCard& card, CardSide side, const ResourceBag& before)
{
    result.visibleAfter = before;
    for (const auto& [coord, corner] : result.covered) {
        const auto& tile = board.tiles().at(coord);
        const auto lost = catalog.at(tile.cardId).face(tile.side).corners[corner].symbol;
        if (lost) result.visibleAfter.remove(*lost);
    }
    addFace(result.visibleAfter, card.face(side));
    if (const auto* bonus = card.bonus(side)) {
        result.points = bonus->evaluate({result.covered.size(), &result.visibleAfter});
    }
}

}  // namespace

PlacementPreview Board::inspect(const CardCatalog& catalog, CardId id, CardSide side, Coord where) const
{
    if (side != CardSide::Front && side != CardSide::Back) return {"Unknown card side.", {}, 0, {}};
    const auto* card = catalog.findPlayable(id);
    if (!card) return {"Choose a playable card.", {}, 0, {}};
    auto result = geometry(catalog, where);
    if (!result) return result;
    const auto before = visibleCounts(catalog);
    if (!before.contains(card->cost(side))) return {"Not enough visible kingdom resources.", {}, 0, {}};
    project(result, *this, catalog, *card, side, before);
    return result;
}

PlacementPreview Board::place(const CardCatalog& catalog, CardId card, CardSide side, Coord where)
{
    auto result = inspect(catalog, card, side, where);
    if (!result) {
        return result;
    }
    apply(card, side, where, result);
    return result;
}

void Board::apply(CardId card, CardSide side, Coord where, const PlacementPreview& result)
{
    tiles_.emplace(where, PlacedCard{where, card, side, {}});
    for (const auto& entry : result.covered) {
        tiles_.at(entry.first).covered.set(entry.second);
    }
}

bool Board::hasPlacement(const CardCatalog& catalog, const std::vector<CardId>& hand) const
{
    const auto before = visibleCounts(catalog);
    for (auto id : hand) {
        const auto* card = catalog.findPlayable(id);
        if (!card || (!before.contains(card->cost(CardSide::Back)) &&
                      !before.contains(card->cost(CardSide::Front)))) continue;
        // Every affordable face shares the same geometric constraints.
        for (const auto& tile : *this)
            for (auto offset : kCornerOffsets)
                if (geometry(catalog, add(tile.coord, offset))) return true;
        return false;
    }
    return false;
}

PlacementBatch::PlacementBatch(const Board& board, const CardCatalog& catalog)
    : board_(board), catalog_(catalog), visible_(board.visibleCounts(catalog))
{
    // Ordered keys preserve the preview numbers and the RandomAI stream.
    for (const auto& tile : board)
        for (auto offset : kCornerOffsets)
            sites_.try_emplace(add(tile.coord, offset));
    for (auto& [pos, site] : sites_) site = board.geometry(catalog, pos);
}

int PlacementBatch::connectionDelta(Coord pos, const Face& face) const
{
    // Only the consumed site and its four neighbors can change membership.
    int delta = -1;
    for (std::size_t i = 0; i < kCornerOffsets.size(); ++i) {
        const auto q = add(pos, kCornerOffsets[i]);
        if (std::abs(q.x) > Board::kBoardLimit || std::abs(q.y) > Board::kBoardLimit ||
            board_.find(q)) continue;
        const auto old = sites_.find(q);
        const bool hidden = face.corners[i].isHidden();
        if (old == sites_.end()) delta += !hidden;
        else if (old->second && hidden) --delta;
    }
    return delta;
}

std::vector<std::pair<Coord, PlacementPreview>> PlacementBatch::previews(CardId id, CardSide side) const
{
    const auto* card = catalog_.findPlayable(id);
    if (!card || (side != CardSide::Front && side != CardSide::Back) ||
        !visible_.contains(card->cost(side))) return {};
    std::vector<std::pair<Coord, PlacementPreview>> valid;
    for (const auto& [pos, site] : sites_) {
        if (!site) continue;
        auto& result = valid.emplace_back(pos, site).second;
        project(result, board_, catalog_, *card, side, visible_);
    }
    return valid;
}

std::vector<std::pair<Coord, PlacementPreview>> Board::previews(const CardCatalog& catalog, CardId card, CardSide side) const
{
    return PlacementBatch(*this, catalog).previews(card, side);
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
