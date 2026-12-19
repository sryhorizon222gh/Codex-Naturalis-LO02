#include "fixtures.hpp"
#include "ai/controller.hpp"

#include <sstream>

using namespace codex;
using namespace codex::ai;
using namespace codex::session;

TEST(ai_controllers, private_view_and_analysis)
{
    Game game(test::players(2), 42);
    THROWS(std::out_of_range, PlayerView(game, 2));
    test::setup(game);
    PlayerView view(game, game.actor());
    const auto& self = game.playerAt(view.seat());
    CHECK(&view.selfHand() == &self.hand());
    CHECK(&view.selfHand() != &game.playerAt(1 - view.seat()).hand());
    CHECK(view.selfSecretObjective() == self.secretObjective());
    CHECK(view.selfSecretObjective() != game.playerAt(1 - view.seat()).secretObjective());
    CHECK(&view.boardOf(1) == &game.playerAt(1).board());
    THROWS(std::out_of_range, view.boardOf(2));
    auto moves = MoveAnalyzer::analyzePlacements(view);
    auto again = MoveAnalyzer::analyzePlacements(view);
    CHECK(!moves.empty() && moves.size() == again.size());
    for (std::size_t i = 0; i < moves.size(); ++i) {
        auto& m = moves[i];
        CHECK(m.score == again[i].score && m.card == again[i].card);
        CHECK(m.side == again[i].side && m.where == again[i].where);
        CHECK(!i || moves[i - 1].score >= m.score);
        CHECK(view.selfBoard().inspect(view.catalog(), m.card, m.side, m.where));
    }
    const auto& m = moves.front();
    CHECK(game.place(view.seat(), m.card, m.side, m.where));
    CHECK(view.phase() == Phase::Draw);
    auto draws = MoveAnalyzer::analyzeDraws(view);
    auto repeat = MoveAnalyzer::analyzeDraws(view);
    CHECK(draws.size() == kAllDrawSources.size() && draws.size() == repeat.size());
    for (std::size_t i = 0; i < draws.size(); ++i) {
        CHECK(draws[i].source == repeat[i].source && draws[i].score == repeat[i].score);
        CHECK(!i || draws[i - 1].score >= draws[i].score);
    }
}

TEST(ai_controllers, mixed_matches)
{
    for (int n = 2; n <= 4; ++n) {
        MatchSession match(test::players(n), n);
        std::vector<std::unique_ptr<PlayerController>> bots;
        for (int i = 0; i < n; ++i) {
            auto type = static_cast<AIType>((i + n) % 3);
            CHECK(aiTypeFrom(toString(type)) == type);
            bots.push_back(makeAI(type, i));
        }
        THROWS(std::runtime_error, runAutomatedMatch(match, bots, 1));
        CHECK(runAutomatedMatch(match, bots) > 0);
        CHECK(!stepAutomatedMatch(match, bots));
    }
}

TEST(ai_controllers, hybrid_replay)
{
    MatchSession match(test::players(3), 14);
    std::vector<std::unique_ptr<PlayerController>> bots(3);
    bots[1] = makeAI(AIType::Heuristic);
    bots[2] = makeAI(AIType::Greedy);
    while (match.game().phase() != Phase::Finished) {
        const auto& g = match.game();
        if (g.actor() != 0) CHECK(stepAutomatedMatch(match, bots));
        else if (g.phase() == Phase::SetupStarter) CHECK(match.chooseStarterSide(0, test::front));
        else if (g.phase() == Phase::SetupObjective) CHECK(match.chooseSecretObjective(0, 1));
        else if (g.phase() == Phase::Draw) {
            for (auto source : kAllDrawSources) {
                if (!g.market().canDraw(source)) continue;
                CHECK(match.draw(0, source));
                break;
            }
        } else if (g.canRest()) CHECK(match.rest(0));
        else {
            auto moves = MoveAnalyzer::analyzePlacements(PlayerView(g, 0));
            const auto& m = moves.at(0);
            CHECK(match.place(0, m.card, m.side, m.where));
        }
        if (match.cursor() == 10) {
            CHECK(match.undo());
            CHECK(match.redo());
            CHECK(match.cursor() == 10);
        }
    }
    auto parsed = deserializeRecord(serializeRecord(match.toRecord()));
    CHECK(parsed.record);
    auto loaded = MatchSession::fromRecord(std::move(*parsed.record));
    CHECK(loaded.session);
    auto& copy = *loaded.session;
    CHECK(copy.seek(0) && copy.seek(copy.actionCount()));
    const auto& final = copy.game().result().value();
    CHECK(final.winners == match.game().result()->winners);
    for (std::size_t i = 0; i < 3; ++i)
        CHECK(final.rows.at(i).total() == match.game().result()->rows.at(i).total());
}

TEST(ai_controllers, benchmark)
{
    THROWS(std::invalid_argument, runBenchmark(0));
    auto first = runBenchmark(15, 1);
    auto second = runBenchmark(15, 1);
    CHECK(first.games == 15 && first.rows.size() == 3 && second.rows.size() == 3);
    CHECK(first.rows[0].type == AIType::Heuristic && first.rows[2].type == AIType::Random);
    CHECK(first.rows[0].avgScore > first.rows[2].avgScore);
    for (std::size_t i = 0; i < 3; ++i) {
        const auto& a = first.rows[i];
        const auto& b = second.rows[i];
        CHECK(a.games == 15 && a.games == b.games && a.type == b.type);
        CHECK(a.wins == b.wins && a.ties == b.ties);
        CHECK(a.avgScore == b.avgScore && a.avgObjectiveScore == b.avgObjectiveScore);
    }
    std::ostringstream out;
    printBenchmark(out, first);
    std::istringstream lines(out.str());
    std::string header, line;
    CHECK(std::getline(lines, header));
    CHECK(header.find("Win%") != std::string::npos && header.find("Avg Obj") != std::string::npos);
    for (const auto& row : first.rows) {
        CHECK(std::getline(lines, line));
        CHECK(line.size() == header.size() && line.find(makeAI(row.type)->name()) == 0);
    }
}
