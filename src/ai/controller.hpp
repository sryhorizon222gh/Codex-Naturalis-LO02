#pragma once

#include "ai/move_analyzer.hpp"
#include "session/session.hpp"

#include <iosfwd>
#include <cstdint>
#include <string_view>

namespace codex::ai {

enum class AIType { Random, Greedy, Heuristic };
const char* toString(AIType type);
std::optional<AIType> aiTypeFrom(std::string_view text);

class PlayerController {
public:
    std::unique_ptr<session::MatchCommand> checkedAction(const PlayerView& view);
    virtual ~PlayerController() = default;
    virtual std::string name() const = 0;
    virtual std::unique_ptr<session::MatchCommand> chooseAction(const PlayerView& view) = 0;
};

class RandomAI final : public PlayerController {
public:
    explicit RandomAI(std::uint32_t seed = 0);
    std::string name() const override { return "Random AI"; }
    std::unique_ptr<session::MatchCommand> chooseAction(const PlayerView& view) override;
private:
    std::uint32_t seed_;
};

class GreedyAI final : public PlayerController {
public:
    std::string name() const override { return "Greedy AI"; }
    std::unique_ptr<session::MatchCommand> chooseAction(const PlayerView& view) override;
};

class HeuristicAI final : public PlayerController {
public:
    explicit HeuristicAI(HeuristicWeights weights = {});
    std::string name() const override { return "Heuristic AI"; }
    std::unique_ptr<session::MatchCommand> chooseAction(const PlayerView& view) override;
private:
    HeuristicWeights weights_;
};

std::unique_ptr<PlayerController> makeAI(AIType type, std::uint32_t seed = 0);

// Replay a recorded response for a configured AI or Tybor. Other seats require
// a supplied controller, whose valid decision starts a branch if history remains.
bool stepAutomatedMatch(session::MatchSession& session,
                        const std::vector<std::unique_ptr<PlayerController>>& controllers);
int runAutomatedMatch(session::MatchSession& session,
                      const std::vector<std::unique_ptr<PlayerController>>& controllers,
                      int maxSteps = 2000, bool validateEachStep = false);

struct BenchmarkRow {
    AIType type;
    int games = 0;
    int wins = 0;
    int ties = 0;
    double avgScore = 0.0;
    double avgObjectiveScore = 0.0;
};

struct BenchmarkResult {
    int games = 0;
    std::vector<BenchmarkRow> rows;
};

BenchmarkResult runBenchmark(int games, std::uint32_t baseSeed = 1,
                             expansions::ExpansionId expansion = expansions::ExpansionId::Standard,
                             RuleConfig rules = {});
void printBenchmark(std::ostream& out, const BenchmarkResult& result);

}  // namespace codex::ai
