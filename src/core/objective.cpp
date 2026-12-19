#include "core/objective.hpp"

#include <algorithm>
#include <limits>
#include <stdexcept>
#include <set>

namespace codex {

namespace {

void searchMatches(const std::vector<PatternMatch>& matches, std::size_t first,
                   std::set<Coord>& used, int chosen, int& best)
{
    best = std::max(best, chosen);
    for (std::size_t i = first; i < matches.size(); ++i) {
        if (chosen + static_cast<int>(matches.size() - i) <= best) {
            return;
        }
        const auto& pattern = matches[i];
        if (std::any_of(pattern.begin(), pattern.end(), [&](Coord tile) {
                return used.count(tile) != 0;
            })) {
            continue;
        }
        used.insert(pattern.begin(), pattern.end());
        searchMatches(matches, i + 1, used, chosen + 1, best);
        for (const auto tile : pattern) {
            used.erase(tile);
        }
    }
}

}  // namespace

int maxDisjointMatches(const std::vector<PatternMatch>& matches)
{
    int best = 0;
    std::set<Coord> used;
    searchMatches(matches, 0, used, 0, best);
    return best;
}

Objective::Objective(ObjectiveId id, std::string name, std::string description, int points)
    : id_(id), name_(std::move(name)), description_(std::move(description)), pointsPerMatch_(points)
{
    if (points <= 0) throw std::invalid_argument("Invalid objective points.");
}

const Objective::Pattern& Objective::pattern() const
{
    static const Pattern empty;
    return empty;
}

PatternObjective::PatternObjective(ObjectiveId id, std::string name, std::string description,
                                   int points, Pattern pattern)
    : Objective(id, std::move(name), std::move(description), points), offsets_(std::move(pattern))
{
    if (offsets_.empty()) throw std::invalid_argument("Empty pattern.");
}

int PatternObjective::countMatches(const Board& board, const CardCatalog& catalog) const
{
    std::vector<PatternMatch> matches;
    const auto origin = offsets_.front().first;
    for (const auto& anchor : board) {
        PatternMatch match;
        for (const auto& [offset, kingdom] : offsets_) {
            Coord pos{anchor.coord.x + offset.x - origin.x, anchor.coord.y + offset.y - origin.y};
            const auto* tile = board.find(pos);
            if (!tile || catalog.at(tile->cardId).kingdom() != kingdom) break;
            match.push_back(pos);
        }
        if (match.size() == offsets_.size()) matches.push_back(std::move(match));
    }
    return maxDisjointMatches(matches);
}

DiagonalObjective::DiagonalObjective(ObjectiveId id, Kingdom k, bool rising)
    : PatternObjective(id, std::string(toString(k)) + " diagonal",
                       rising ? "Three cards from SW to NE" : "Three cards from NW to SE", 2,
                       {{{-1, rising ? 1 : -1}, k}, {{0, 0}, k}, {{1, rising ? -1 : 1}, k}}),
      kingdom_(k)
{
}

bool DiagonalObjective::matchesCardHint(const PlayableCard& card) const
{
    return card.kingdom() == kingdom_;
}

LShapedObjective::LShapedObjective(ObjectiveId id, Kingdom primary, Kingdom secondary, Coord tip)
    : PatternObjective(id, std::string(toString(primary)) + " L + " + toString(secondary),
                       std::string("Vertical pair with ") + toString(secondary) +
                           (tip.y > 0 ? (tip.x > 0 ? " SE" : " SW") : (tip.x > 0 ? " NE" : " NW")),
                       3, {{{0, -2 * tip.y}, primary}, {{0, 0}, primary}, {tip, secondary}}),
      primaryKingdom_(primary)
{
}

bool LShapedObjective::matchesCardHint(const PlayableCard& card) const
{
    // Tybor follows the v2.0 rule: only the primary kingdom qualifies.
    return card.kingdom() == primaryKingdom_;
}

namespace {

bool frontShows(const PlayableCard& card, Symbol symbol)
{
    const auto& face = card.face(CardSide::Front);
    const auto& center = face.centerSymbols;
    if (std::find(center.begin(), center.end(), symbol) != center.end()) return true;
    for (const auto& corner : face.corners) {
        if (corner.symbol == symbol) return true;
    }
    return false;
}

}  // namespace

SymbolCountObjective::SymbolCountObjective(ObjectiveId id, Symbol symbol, int count, int points)
    : Objective(id, std::to_string(count) + " " + toString(symbol), "Count visible groups", points),
      symbol_(symbol), count_(count)
{
    if (count <= 0) throw std::invalid_argument("Invalid group size.");
}

int SymbolCountObjective::countMatches(const Board& board, const CardCatalog& catalog) const
{
    return board.visibleCounts(catalog).count(symbol_) / count_;
}

bool SymbolCountObjective::matchesCardHint(const PlayableCard& card) const
{
    return isKingdom(symbol_) ? toSymbol(*card.kingdom()) == symbol_ : frontShows(card, symbol_);
}

ObjectSetObjective::ObjectSetObjective(ObjectiveId id, std::vector<Symbol> symbols, int points)
    : Objective(id, "Three Objects", "One Quill, one Inkwell and one Manuscript", points),
      symbols_(std::move(symbols))
{
    if (symbols_.empty()) throw std::invalid_argument("Empty set.");
}

int ObjectSetObjective::countMatches(const Board& board, const CardCatalog& catalog) const
{
    const auto visible = board.visibleCounts(catalog);
    int matches = std::numeric_limits<int>::max();
    for (auto s : symbols_) matches = std::min(matches, visible.count(s));
    return matches;
}

bool ObjectSetObjective::matchesCardHint(const PlayableCard& card) const
{
    for (auto s : symbols_) {
        if (frontShows(card, s)) return true;
    }
    return false;
}

ObjectiveCatalog::ObjectiveCatalog(std::vector<std::unique_ptr<Objective>> entries)
{
    for (auto& entry : entries) add(std::move(entry));
}

void ObjectiveCatalog::add(std::unique_ptr<Objective> entry)
{
    if (!entry || entry->id() <= 0 || entry->name().empty() || entries_.count(entry->id())) {
        throw std::invalid_argument("Missing or invalid objective or duplicate ID.");
    }
    const auto id = entry->id();
    entries_.emplace(id, std::move(entry));
}

std::vector<ObjectiveId> ObjectiveCatalog::allIds() const
{
    std::vector<ObjectiveId> ids;
    for (const auto& entry : entries_) ids.push_back(entry.first);
    return ids;
}

}  // namespace codex
