#include "core/game.hpp"

#include <algorithm>
#include <iostream>
#include <numeric>
#include <random>
#include <sstream>
#include <stdexcept>

using namespace canopy;

namespace {
enum Policy { Random, Greedy, Resource, Objective, Balanced, Space };

void require(bool ok)
{
    if (!ok) throw std::runtime_error("simulation invariant failed");
}

// Count open connection points, not distinct legal coordinates.
int openCorners(const Face& face)
{
    return 4 - static_cast<int>(std::count(face.ports.begin(), face.ports.end(), Symbol::Closed));
}

double value(const Game& game, int policy, CardId id, Side side, Coord pos, const Placement& p)
{
    if (policy == Random) return 0;
    if (policy == Greedy) return p.points;
    int resources = std::accumulate(p.after.begin(), p.after.begin()+4, 0);
    if (policy == Resource) return resources;
    const auto& card = game.catalog().at(id);
    int space = openCorners(card.face(side)) - 2 * static_cast<int>(p.covered.size());
    if (policy == Space) return space;

    const auto& player = game.activePlayer();
    const auto& ids = game.publicGoals();
    double goalValue = 0;
    std::optional<Board> projected;
    for (auto goalId : {ids[0], ids[1], player.privateGoal.value()}) {
        const auto& goal = game.objectivesTable().at(goalId);
        if (!goal.patterns.empty()) {
            if (!projected) {
                projected = player.board;
                require(bool(projected->place(game.catalog(), id, side, pos)));
            }
            goalValue += scoreGoal(game.catalog(), *projected, goal).points;
        } else {
            double sets = 1000;
            for (std::size_t i = 0; i < p.after.size(); ++i) {
                if (goal.required[i]) sets = std::min(sets, double(p.after[i])/goal.required[i]);
            }
            goalValue += sets * goal.points;
        }
    }
    if (policy == Objective) return goalValue;
    return p.points + 0.7 * goalValue + 0.35 * resources + 0.1 * space;
}

struct Move { CardId id; Side side; Coord pos; int points; Counts after; };

void simulate(std::ostream& out, int index, unsigned seed, bool atlas, bool quick,
              int opponent, const std::string& lineup)
{
    const int n = static_cast<int>(lineup.size());
    require(n >= 1 && n <= 4 && lineup.find_first_not_of("012345") == std::string::npos);
    auto rules = quick ? RuleConfig::quick() : RuleConfig::classic();
    rules.atlas = atlas;
    rules.opponent = static_cast<Opponent>(opponent);
    Game g(std::vector<std::string>(n, "bot"), seed, rules);
    std::mt19937 rng(seed ^ 0xb73a29u);
    auto pick = [&](int k) { return std::uniform_int_distribution<int>(0,k-1)(rng); };
    std::vector<std::vector<int>> played(n);
    std::vector<int> rests(n);
    while (g.phase() == Phase::Setup) {
        const auto side = pick(2) ? Side::Front : Side::Back;
        require(bool(g.setup(g.actor(), side, pick(2))));
    }
    const auto first = g.actor();
    for (int step = 0; g.phase() != Phase::Finished; ++step) {
        require(step < 400);
        const auto seat = g.actor();
        if (g.phase() == Phase::Rival) {
            require(bool(g.playRival()));
        } else if (g.phase() == Phase::Draw) {
            std::vector<Source> options;
            for (auto source : drawSources) if (g.market().canDraw(source)) options.push_back(source);
            require(!options.empty());
            require(bool(g.draw(seat, options[pick(static_cast<int>(options.size()))])));
        } else {
            require(g.phase() == Phase::Place);
            const auto& player = g.activePlayer();
            std::optional<Move> best;
            double high = -1e9;
            int ties = 0;
            for (auto id : player.hand) for (auto side : {Side::Front, Side::Back}) {
                for (const auto& [pos, p] : player.board.previews(g.catalog(), id, side)) {
                    const auto score = value(g, lineup.at(seat)-'0', id, side, pos, p);
                    if (score < high) continue;
                    if (score > high) { high = score; ties = 0; }
                    if (++ties == 1 || pick(ties) == 0) best = Move{id, side, pos, p.points, p.after};
                }
            }
            if (!best) {
                ++rests.at(seat);
                require(g.canRest() && bool(g.rest(seat)));
            } else {
                const auto action = g.place(seat, best->id, best->side, best->pos);
                require(action && action.points == best->points && player.board.visible(g.catalog()) == best->after);
                played.at(seat).push_back(best->side == Side::Front ? best->id : -best->id);
            }
        }
    }
    const auto& result = g.result().value();
    require(!result.winners.empty());
    for (int i = 0; i < n; ++i) {
        const auto& row = result.rows.at(i);
        const auto& player = g.playerAt(i);
        require(played[i].size()+rests[i] == static_cast<unsigned>(g.round()));
        require(player.immediate == row.immediate && row.goals.size() == 3);
        const bool won = std::count(result.winners.begin(), result.winners.end(), i);
        out << index << ',' << seed << ',' << atlas << ',' << quick << ',' << opponent << ','
            << lineup << ',' << i << ',' << (i+n-first)%n << ',' << lineup[i] << ',' << g.round()
            << ',' << static_cast<int>(g.endReason().value()) << ',' << row.immediate << ','
            << row.goalPoints() << ',' << (won ? 1.0/result.winners.size() : 0) << ','
            << result.winners.size() << ',' << (n==1 ? result.rows[1].total() : 0) << ',' << rests[i];
        std::size_t j = 0;
        for (auto goal : {g.publicGoals()[0], g.publicGoals()[1], player.privateGoal.value()})
            out << ',' << g.objectivesTable()[goal].name << ',' << row.goals[j++].points;
        out << ',';
        for (auto id : played[i]) out << id << ' ';
        out << '\n';
    }
}
} // namespace

int main(int argc, char** argv)
{
    int index = -1;
    try {
        if (argc == 2 && std::string(argv[1]) == "--check") {
            std::ostringstream a,b;
            for (auto* s : {&a,&b}) {
                simulate(*s,1,42,true,false,2,"4");
                simulate(*s,2,128,false,true,0,"0123");
            }
            require(!a.str().empty() && a.str()==b.str());
            return 0;
        }
        unsigned seed;
        int atlas,quick,opponent;
        std::string lineup;
        while (std::cin >> index >> seed >> atlas >> quick >> opponent >> lineup)
            simulate(std::cout,index,seed,atlas,quick,opponent,lineup);
        require(std::cin.eof() && index >= 0);
    } catch (const std::exception& e) {
        std::cerr << "Game " << index << ": " << e.what() << '\n';
        return 1;
    }
}
