#pragma once

#include "core/board.hpp"

#include <array>
#include <string>
#include <vector>

namespace canopy {

using HabitatPattern = std::array<std::pair<Coord, Symbol>, 3>;
using PatternMatch = std::array<Coord, 3>;

struct Goal {
    std::string name;
    std::string description;
    int points;
    Counts required{};
    std::vector<HabitatPattern> patterns;
    bool base = false;
};

struct GoalScore {
    std::string name;
    int groups;
    int points;
};

const std::vector<Goal>& baseGoals();
int maxDisjointMatches(const std::vector<PatternMatch>& matches);
GoalScore scoreGoal(const Catalog& catalog, const Board& board, const Goal& goal);
const std::vector<Goal>& goals(bool atlas = false, bool solo = false);

}  // namespace canopy
