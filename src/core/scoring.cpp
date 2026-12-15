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
                        (goal.base && catalog.at(tile->second.card).kind == Kind::Base) || catalog.at(tile->second.card).habitat != habitat) {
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

const std::vector<Goal>& goals(bool atlas, bool solo)
{
    using S = Symbol;
    static const auto build = [](bool single) {
        std::vector<Goal> list{
            {"Understory", "One Fern and one Rain per group", 1, {1, 1, 0, 0, 0, 0, 0}, {}},
            {"Dry Air", "One Clay and one Wind per group", 1, {0, 0, 1, 1, 0, 0, 0}, {}},
            {"Four Habitats", "One of each habitat per group", 2, {1, 1, 1, 1, 0, 0, 0}, {}},
            {"Field Record", "One Track and one Sketch per group", 3, {0, 0, 0, 0, 1, 1, 0}, {}},
            {"Listening Posts", "Two Calls and one Wind per group", 3, {0, 0, 0, 1, 0, 0, 2}, {}},
            {"Rain Prints", "Two Rain and one Track per group", 3, {0, 2, 0, 0, 1, 0, 0}, {}},
            {"Clay Palette", "One Clay and two Sketches per group", 3, {0, 0, 1, 0, 0, 2, 0}, {}},
            {"Wet Transect", "Fern at Rain's NW and Clay at Rain's SE", 5, {},
                {HabitatPattern{{{{0, 0}, S::Rain}, {{-1, -1}, S::Fern}, {{1, 1}, S::Clay}}}}},
            {"Wind Fork", "Clay at Wind's NE and Rain at Wind's SE", 5, {},
                {HabitatPattern{{{{0, 0}, S::Wind}, {{1, -1}, S::Clay}, {{1, 1}, S::Rain}}}}},
            {"Fern Arc", "Wind and Rain on Fern's two upper or two lower corners", 5, {},
                {HabitatPattern{{{{0, 0}, S::Fern}, {{-1, -1}, S::Wind}, {{1, -1}, S::Rain}}},
                 HabitatPattern{{{{0, 0}, S::Fern}, {{1, 1}, S::Wind}, {{-1, 1}, S::Rain}}}}}
        };
        if (single) {
            list[0].points = list[1].points = 2;
            list[2].points = 4;
            return list;
        }
        for (auto& goal : list) {
            if (goal.patterns.empty()) continue;
            const auto originals = goal.patterns;
            for (auto pattern : originals) {
                for (auto& part : pattern) part.first.x = -part.first.x;
                goal.patterns.push_back(pattern);
            }
            goal.description += " (left-right mirrors also count)";
        }
        return list;
    };
    static const auto extend = [](std::vector<Goal> all) {
        all.push_back({"Fern Bank", "Three Fern", 2, {3}, {}});
        all.push_back({"Rain Gauge", "Three Rain", 2, {0, 3}, {}});
        all.push_back({"Clay Bed", "Three Clay", 2, {0, 0, 3}, {}});
        all.push_back({"Wind Map", "Three Wind", 2, {0, 0, 0, 3}, {}});
        all.push_back({"Expedition", "Track, Sketch and Call", 3, {0, 0, 0, 0, 1, 1, 1}, {}});
        all.push_back({"Echo", "Two Calls", 2, {0, 0, 0, 0, 0, 0, 2}, {}});
        return all;
    };
    static const auto catalog = build(false);
    static const auto extended = extend(catalog);
    static const auto originalSolo = build(true);
    static const auto atlasSolo = extend(originalSolo);
    if (solo) return atlas ? atlasSolo : originalSolo;
    return atlas ? extended : catalog;
}

}  // namespace canopy
