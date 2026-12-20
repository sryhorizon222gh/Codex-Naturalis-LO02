#include "ai/controller.hpp"

#include <chrono>
#include <iostream>
#include <string_view>

using namespace codex;
using namespace codex::ai;
using namespace codex::session;

template<class F>
void measure(const char* label, int iterations, F run)
{
    using Clock = std::chrono::steady_clock;
    int checksum = 0;
    const auto start = Clock::now();
    for (int i = 0; i < iterations; ++i) checksum += run(i);
    const auto us = std::chrono::duration<double, std::micro>(Clock::now() - start);
    std::cout << label << " us/op " << us.count() / iterations << " checksum " << checksum << '\n';
}

void measureTybor(RivalDifficulty difficulty, unsigned firstSeed)
{
    constexpr int games = 500;
    int wins = 0;
    MatchConfig config;
    config.rules.rivalDifficulty = difficulty;
    std::cout << "Tybor " << toString(difficulty) << " first seed " << firstSeed << ' ';
    measure("match", games, [&](int i) {
        MatchSession match({{"Tester", PawnColor::Blue}}, firstSeed + i, config);
        std::vector<std::unique_ptr<PlayerController>> bots;
        bots.push_back(makeAI(AIType::Heuristic));
        const auto steps = runAutomatedMatch(match, bots);
        wins += match.game().result()->winners.front() == 0;
        return steps;
    });
    std::cout << "Heuristic wins " << wins << '/' << games << '\n';
}

int main(int argc, char** argv)
{
    if (argc == 2 && std::string_view(argv[1]) == "--tybor") {
        measureTybor(RivalDifficulty::Standard, 0);
        for (auto level : {RivalDifficulty::Easy, RivalDifficulty::Standard, RivalDifficulty::Hard})
            measureTybor(level, 10000);
        return 0;
    }
    if (argc != 1) return 2;
    std::vector<PlayerConfig> players{{"A", PawnColor::Red}, {"B", PawnColor::Blue}, {"C", PawnColor::Green}};
    MatchSession fixed(players, 157);
    std::vector<std::unique_ptr<PlayerController>> bots;
    for (int i = 0; i < 3; ++i) bots.push_back(makeAI(AIType::Random, 157 + i));
    const auto& game = fixed.game();
    while (game.round() < 12 || game.phase() != Phase::Place)
        if (!stepAutomatedMatch(fixed, bots)) return 1;
    PlayerView view(game, game.actor());
    Board line;
    line.placeStarter(game.catalog(), 81, CardSide::Back);
    for (int i = 1; i <= 18; ++i) line.place(game.catalog(), 1, CardSide::Back, {i, -i});
    Board column;
    column.placeStarter(game.catalog(), 81, CardSide::Back);
    for (int y = 1; y <= 23; y += 2) {
        column.place(game.catalog(), 1, CardSide::Back, {-1, y});
        column.place(game.catalog(), 11, CardSide::Back, {0, y+1});
    }
    measure("column", 1000, [&](int) { return game.objectives().at(91).countMatches(column, game.catalog()); });
    measure("preview", 5000, [&](int) {
        return int(view.selfBoard().previews(game.catalog(), 1, CardSide::Back).size());
    });
    measure("diagonal", 500, [&](int) { return game.objectives().at(87).countMatches(line, game.catalog()); });
    measure("analysis", 500, [&](int) { return int(MoveAnalyzer::analyzePlacements(view).size()); });
    measure("history", 100000, [&](int) { return int(view.decisionIndex()); });
    const AIType types[]{AIType::Heuristic, AIType::Greedy, AIType::Random};
    BenchmarkRow rows[]{{types[0]}, {types[1]}, {types[2]}};
    measure("match", 300, [&](int i) {
        const auto seed = 1 + i / 3;
        MatchSession match(players, seed);
        for (int s = 0; s < 3; ++s) bots[s] = makeAI(types[(s+i)%3], seed);
        int steps = runAutomatedMatch(match, bots);
        const auto& result = *match.game().result();
        for (int s = 0; s < 3; ++s) {
            auto& row = rows[(s+i)%3];
            row.avgScore += result.rows[s].total();
            row.avgObjectiveScore += result.rows[s].objectivePoints();
        }
        for (auto s : result.winners) {
            auto& row = rows[(s+i)%3];
            if (result.winners.size() == 1) ++row.wins;
            else ++row.ties;
        }
        return steps;
    });
    for (auto row : rows)
        std::cout << toString(row.type) << ' ' << row.wins << ' ' << row.ties << ' '
                  << row.avgScore / 300 << ' ' << row.avgObjectiveScore / 300 << '\n';
}
