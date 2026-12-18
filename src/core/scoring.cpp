#include "core/scoring.hpp"

#include <algorithm>
#include <limits>
#include <set>

namespace canopy {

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

GoalScore scoreGoal(const Catalog& catalog, const Board& board, const Goal& goal)
{
    int groups = 0;
    if (goal.patterns.empty()) {
        const auto visible = board.visible(catalog);
        int limit = std::numeric_limits<int>::max();
        for (std::size_t i = 0; i < goal.required.size(); ++i) {
            if (goal.required[i] > 0) {
                limit = std::min(limit, visible[i] / goal.required[i]);
            }
        }
        if (limit != std::numeric_limits<int>::max()) {
            groups = limit;
        }
    } else {
        std::set<PatternMatch> matches;
        for (const auto& placed : board.tiles()) {
            for (const auto& pattern : goal.patterns) {
                PatternMatch match{};
                bool valid = true;
                for (std::size_t i = 0; i < pattern.size(); ++i) {
                    const auto& [offset, habitat] = pattern[i];
                    match[i] = {placed.first.x + offset.x, placed.first.y + offset.y};
                    const auto tile = board.tiles().find(match[i]);
                    if (tile == board.tiles().end() ||
                        catalog.at(tile->second.card).kind == Kind::Base || catalog.at(tile->second.card).habitat != habitat) {
                        valid = false;
                        break;
                    }
                }
                if (valid) {
                    std::sort(match.begin(), match.end());
                    matches.insert(match);
                }
            }
        }
        groups = maxDisjointMatches({matches.begin(), matches.end()});
    }
    return {goal.name, groups, groups * goal.points};
}

}  // namespace canopy
