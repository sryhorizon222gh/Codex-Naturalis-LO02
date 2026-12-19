#include "ai/controller.hpp"
#include "core/validator.hpp"

#include <algorithm>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <tuple>

namespace codex::ai {
using namespace session;

const char* toString(AIType type)
{
    switch (type) {
    case AIType::Random: return "random";
    case AIType::Greedy: return "greedy";
    case AIType::Heuristic: return "heuristic";
    }
    throw std::invalid_argument("Invalid AI type");
}

std::optional<AIType> aiTypeFrom(std::string_view text)
{
    for (auto type : {AIType::Random, AIType::Greedy, AIType::Heuristic})
        if (text == toString(type)) return type;
    return {};
}

RandomAI::RandomAI(std::uint32_t seed) : rng_(seed) {}
HeuristicAI::HeuristicAI(HeuristicWeights weights) : weights_(weights) {}

std::unique_ptr<PlayerController> makeAI(AIType type, std::uint32_t seed)
{
    switch (type) {
    case AIType::Random: return std::make_unique<RandomAI>(seed);
    case AIType::Greedy: return std::make_unique<GreedyAI>();
    case AIType::Heuristic: return std::make_unique<HeuristicAI>();
    }
    throw std::invalid_argument("Invalid AI type");
}

namespace {

int symbols(const ResourceBag& bag)
{
    int total = 0;
    for (auto entry : bag) total += entry.second;
    return total;
}

// Random and greedy need legal previews only, without objective simulations.
auto previews(const PlayerView& view)
{
    std::vector<PlacementEvaluation> moves;
    const int before = symbols(view.selfBoard().visibleCounts(view.catalog()));
    for (auto id : view.selfHand()) {
        for (auto side : {CardSide::Front, CardSide::Back}) {
            for (const auto& [pos, preview] : view.selfBoard().previews(view.catalog(), id, side)) {
                PlacementEvaluation move{id, side, pos};
                move.immediatePoints = preview.points;
                move.coveredCorners = static_cast<int>(preview.covered.size());
                move.resourceDelta = symbols(preview.visibleAfter) - before;
                moves.push_back(move);
            }
        }
    }
    return moves;
}

auto place(std::size_t seat, const PlacementEvaluation& move)
{
    return std::make_unique<PlaceCardCommand>(seat, move.card, move.side, move.where);
}

DrawSource greedyDraw(const PlayerView& view)
{
    const auto bag = view.selfBoard().visibleCounts(view.catalog());
    std::optional<DrawSource> best;
    int points = -1;
    for (auto source : {DrawSource::GoldA, DrawSource::GoldB}) {
        if (auto id = view.market().visible(source)) {
            const auto& card = view.catalog().at(*id);
            if (!bag.contains(card.cost(CardSide::Front))) continue;
            const auto* bonus = card.bonus(CardSide::Front);
            int value = bonus ? bonus->printedPoints() : 0;
            if (value > points) {
                points = value;
                best = source;
            }
        }
    }
    if (best) return *best;
    for (auto source : kAllDrawSources)
        if (view.market().canDraw(source)) return source;
    throw std::logic_error("No legal draw");
}

}  // namespace

std::unique_ptr<MatchCommand> RandomAI::chooseAction(const PlayerView& v)
{
    const auto seat = v.seat();
    switch (v.phase()) {
    case Phase::SetupStarter:
        return std::make_unique<ChooseStarterCommand>(seat, nextIndex(rng_, 2) ? CardSide::Back : CardSide::Front);
    case Phase::SetupObjective:
        return std::make_unique<ChooseObjectiveCommand>(seat, nextIndex(rng_, v.selfOfferedObjectives().size()));
    case Phase::Place: {
        auto moves = previews(v);
        if (moves.empty()) return std::make_unique<RestCommand>(seat);
        return place(seat, moves[nextIndex(rng_, moves.size())]);
    }
    case Phase::Draw: {
        std::vector<DrawSource> sources;
        for (auto source : kAllDrawSources)
            if (v.market().canDraw(source)) sources.push_back(source);
        return std::make_unique<DrawCardCommand>(seat, sources.at(nextIndex(rng_, sources.size())));
    }
    default: throw std::logic_error("No player action");
    }
}

std::unique_ptr<MatchCommand> GreedyAI::chooseAction(const PlayerView& v)
{
    const auto seat = v.seat();
    switch (v.phase()) {
    case Phase::SetupStarter: return std::make_unique<ChooseStarterCommand>(seat, CardSide::Back);
    case Phase::SetupObjective: return std::make_unique<ChooseObjectiveCommand>(seat, 0);
    case Phase::Place: {
        auto moves = previews(v);
        if (moves.empty()) return std::make_unique<RestCommand>(seat);
        auto rank = [](const auto& m) { return std::tie(m.immediatePoints, m.coveredCorners, m.resourceDelta); };
        return place(seat, *std::max_element(moves.begin(), moves.end(),
                     [&](const auto& a, const auto& b) { return rank(a) < rank(b); }));
    }
    case Phase::Draw: return std::make_unique<DrawCardCommand>(seat, greedyDraw(v));
    default: throw std::logic_error("No player action");
    }
}

std::unique_ptr<MatchCommand> HeuristicAI::chooseAction(const PlayerView& v)
{
    const auto seat = v.seat();
    switch (v.phase()) {
    case Phase::SetupStarter:
        return std::make_unique<ChooseStarterCommand>(seat, MoveAnalyzer::recommendStarterSide(v));
    case Phase::SetupObjective:
        return std::make_unique<ChooseObjectiveCommand>(seat, MoveAnalyzer::recommendSecretObjective(v));
    case Phase::Place: {
        auto moves = MoveAnalyzer::analyzePlacements(v, weights_);
        if (moves.empty()) return std::make_unique<RestCommand>(seat);
        return place(seat, moves.front());
    }
    case Phase::Draw:
        return std::make_unique<DrawCardCommand>(seat, MoveAnalyzer::analyzeDraws(v, weights_).at(0).source);
    default: throw std::logic_error("No player action");
    }
}

bool stepAutomatedMatch(MatchSession& session, const std::vector<std::unique_ptr<PlayerController>>& controllers)
{
    const auto& game = session.game();
    if (game.phase() == Phase::Finished) return false;
    ActionResult result;
    if (game.phase() == Phase::Rival) result = session.playRival();
    else {
        const auto& controller = controllers.at(game.actor());
        if (!controller) throw std::logic_error("Missing player controller");
        auto action = controller->chooseAction(PlayerView(game, game.actor()));
        if (!action) throw std::logic_error("Missing player action");
        result = session.execute(std::move(action));
    }
    if (!result) throw std::logic_error(result.error);
    return true;
}

int runAutomatedMatch(MatchSession& session, const std::vector<std::unique_ptr<PlayerController>>& controllers,
                      int maxSteps, bool validateEachStep)
{
    auto validate = [&] {
        if (!validateEachStep) return;
        auto report = GameStateValidator::validate(session.game());
        if (!report) throw std::runtime_error(report.errors.front());
    };
    validate();
    int steps = 0;
    while (session.game().phase() != Phase::Finished) {
        if (steps >= maxSteps) throw std::runtime_error("Match step limit exceeded");
        stepAutomatedMatch(session, controllers);
        ++steps;
        validate();
    }
    return steps;
}

BenchmarkResult runBenchmark(int games, std::uint32_t baseSeed, expansions::ExpansionId expansion, RuleConfig rules)
{
    if (games < 1) throw std::invalid_argument("Expected positive game count");
    BenchmarkResult result{games, {{AIType::Heuristic}, {AIType::Greedy}, {AIType::Random}}};
    for (int i = 0; i < games; ++i) {
        const auto seed = baseSeed + i;
        std::vector<PlayerConfig> players;
        std::vector<std::unique_ptr<PlayerController>> controllers;
        auto rowFor = [&](std::size_t seat) -> BenchmarkRow& { return result.rows[2 - (seat + i % 3) % 3]; };
        for (std::size_t seat = 0; seat < 3; ++seat) {
            controllers.push_back(makeAI(rowFor(seat).type, seed));
            players.push_back({controllers.back()->name(), static_cast<PawnColor>(seat)});
        }
        MatchSession match(std::move(players), seed, {rules, expansion});
        runAutomatedMatch(match, controllers);
        const auto& final = *match.game().result();
        for (std::size_t seat = 0; seat < 3; ++seat) {
            auto& row = rowFor(seat);
            ++row.games;
            row.avgScore += final.rows[seat].total();
            row.avgObjectiveScore += final.rows[seat].objectivePoints();
        }
        for (auto seat : final.winners) {
            if (final.winners.size() == 1) ++rowFor(seat).wins;
            else ++rowFor(seat).ties;
        }
    }
    for (auto& row : result.rows) {
        row.avgScore /= games;
        row.avgObjectiveScore /= games;
    }
    return result;
}

void printBenchmark(std::ostream& out, const BenchmarkResult& result)
{
    std::ostringstream table;
    table << "AI              Games   Wins   Ties    Win%  Avg Score   Avg Obj\n"
          << std::fixed << std::setprecision(2);
    for (const auto& row : result.rows) {
        table << std::left << std::setw(15) << makeAI(row.type)->name() << std::right
              << std::setw(6) << row.games << std::setw(7) << row.wins << std::setw(7) << row.ties
              << std::setw(8) << (row.games ? 100.0 * row.wins / row.games : 0.0)
              << std::setw(11) << row.avgScore << std::setw(10) << row.avgObjectiveScore << '\n';
    }
    out << table.str();
}

}  // namespace codex::ai
