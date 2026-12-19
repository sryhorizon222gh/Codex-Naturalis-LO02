#include "fixtures.hpp"
#include "ai/controller.hpp"

#include <sstream>
#include <type_traits>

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

TEST(ai_controllers, opaque_market)
{
    auto decks = shuffledDeckOrder(StandardCardFactory{}.createCatalog(), 1);
    auto build = [&] {
        Game g(StandardCardFactory{}.createCatalog(), StandardObjectiveFactory{}.createCatalog(),
               test::players(2), decks, nullptr, 1);
        test::setup(g);
        test::playCard(g);
        return g;
    };
    auto a = build();
    std::swap(decks.resource[0], decks.resource[1]);
    auto b = build();
    PlayerView x(a, a.actor()), y(b, b.actor());
    CHECK(!std::is_convertible_v<decltype(x.market()), Market>);
    for (auto kind : {CardCategory::Resource, CardCategory::Gold}) {
        CHECK(x.market().deckSize(kind) == y.market().deckSize(kind));
        CHECK(x.market().topKingdom(kind) == y.market().topKingdom(kind));
    }
    for (auto source : kAllDrawSources) {
        CHECK(x.market().visible(source) == y.market().visible(source));
        CHECK(x.market().canDraw(source) == y.market().canDraw(source));
    }
    for (auto type : {AIType::Random, AIType::Greedy, AIType::Heuristic})
        CHECK(makeAI(type, 5)->chooseAction(x)->serialize() == makeAI(type, 5)->chooseAction(y)->serialize());
}

TEST(ai_controllers, reject_controller_code_in_game)
{
    struct Probe final : MatchCommand {
        ActionResult execute(Game& g) const override { return g.chooseStarterSide(0, test::back); }
        std::string describe(const std::vector<PlayerConfig>&) const override { return {}; }
        std::string serialize() const override { return "starter 0 b"; }
        std::unique_ptr<MatchCommand> clone() const override { return std::make_unique<Probe>(); }
    };
    struct Controller final : PlayerController {
        std::string name() const override { return "Probe"; }
        std::unique_ptr<MatchCommand> chooseAction(const PlayerView&) override { return std::make_unique<Probe>(); }
    };
    MatchSession match(test::players(2), 1);
    std::vector<std::unique_ptr<PlayerController>> bots;
    bots.push_back(std::make_unique<Controller>());
    THROWS(std::logic_error, stepAutomatedMatch(match, bots));
    CHECK(match.cursor() == 0 && match.game().actor() == 0);
}

TEST(ai_controllers, resume_mid_response)
{
    MatchConfig config;
    config.aiSeats = {{1, "random"}, {2, "random"}};
    MatchSession match(test::players(3), 1, config);
    CHECK(match.chooseStarterSide(0, test::back));
    CHECK(match.chooseStarterSide(1, test::front));
    CHECK(match.chooseStarterSide(2, test::back));
    const auto saved = serializeRecord(match.toRecord());
    CHECK(match.seek(1));
    // The original commands must suffice even if no controller is available.
    CHECK(stepAutomatedMatch(match, {}) && match.cursor() == 2);
    CHECK(stepAutomatedMatch(match, {}) && serializeRecord(match.toRecord()) == saved);
}

TEST(ai_controllers, human_history_requires_controller)
{
    MatchConfig config;
    config.aiSeats[1] = "random";
    MatchSession m(test::players(2), 1, config);
    CHECK(m.chooseStarterSide(0, test::front) && m.undo());
    THROWS(std::out_of_range, stepAutomatedMatch(m, {}));
    CHECK(m.cursor() == 0 && m.canRedo());
    std::vector<std::unique_ptr<PlayerController>> bots(1);
    THROWS(std::logic_error, stepAutomatedMatch(m, bots));
    CHECK(m.cursor() == 0 && m.canRedo());
    bots[0] = makeAI(AIType::Greedy);
    CHECK(stepAutomatedMatch(m, bots));
    CHECK(m.game().playerAt(0).starterSide() == test::back);
}

namespace {
void verifyFinal(unsigned seed)
{
    MatchSession match(test::players(2), seed);
    std::vector<std::unique_ptr<PlayerController>> bots;
    bots.push_back(makeAI(AIType::Random, seed));
    bots.push_back(makeAI(AIType::Greedy));
    const auto& game = match.game();
    while (game.stage() != RoundStage::Final || game.actor() != 0 || game.phase() != Phase::Place)
        CHECK(stepAutomatedMatch(match, bots));
    PlayerView view(game, 0);
    const auto& board = view.selfBoard();
    const auto& catalog = view.catalog();
    auto goals = view.publicObjectives();
    goals.push_back(view.selfSecretObjective().value());
    auto score = [&](const Board& b) {
        int points = 0;
        for (auto id : goals) points += view.objectives().at(id).score(b, catalog);
        return points;
    };
    const int base = score(board);
    std::set<Coord> candidates;
    for (const auto& tile : board)
        for (auto d : kCornerOffsets) candidates.insert({tile.coord.x+d.x, tile.coord.y+d.y});
    std::optional<std::pair<int, int>> best;
    for (auto card : view.selfHand()) {
        for (auto side : {CardSide::Front, CardSide::Back}) {
            for (auto pos : candidates) {
                if (!board.inspect(catalog, card, side, pos)) continue;
                Board copy = board;
                auto actual = copy.place(catalog, card, side, pos);
                CHECK(actual);
                int delta = score(copy) - base;
                auto rank = std::make_pair(actual.points + delta, delta);
                if (!best || rank > *best) best = rank;
            }
        }
    }
    const auto moves = MoveAnalyzer::analyzePlacements(view);
    CHECK(best && !moves.empty());
    const auto& m = moves.front();
    CHECK(std::make_pair(m.immediatePoints + m.objectiveDelta, m.objectiveDelta) == *best);
    if (seed == 157 || seed == 469) {
        CHECK(best->first == 4);
        CHECK(m.card == (seed == 157 ? 64 : 29));
    }
}
}

TEST(ai_controllers, final_157) { verifyFinal(157); }
TEST(ai_controllers, final_469) { verifyFinal(469); }
TEST(ai_controllers, final_exhaustive)
{
#ifdef CODEX_EXTENDED_TESTS
    for (unsigned seed = 0; seed < 500; ++seed) verifyFinal(seed);
#else
    for (unsigned seed = 0; seed < 32; ++seed) verifyFinal(seed);
    verifyFinal(255);  // Equal total, different objective points.
#endif
}

TEST(ai_controllers, starter_market)
{
    std::map<CardId, std::set<CardSide>> choices;
    for (int seed = 0; seed < 300; ++seed) {
        Game game(test::players(2), seed);
        PlayerView view(game, game.actor());
        CHECK(view.selfHand().empty() && view.selfOfferedObjectives().empty());
        choices[view.selfStarterCard()].insert(MoveAnalyzer::recommendStarterSide(view));
    }
    CHECK(choices.size() == 6);
    CHECK(std::any_of(choices.begin(), choices.end(), [](const auto& p) { return p.second.size() > 1; }));
}

TEST(ai_controllers, distinct_connections)
{
    Game game(test::players(2), 42);
    test::setup(game);
    PlayerView view(game, game.actor());
    auto moves = MoveAnalyzer::analyzeCard(view, 15, CardSide::Front);
    auto it = std::find_if(moves.begin(), moves.end(), [](const auto& m) { return m.where == Coord{1,1}; });
    CHECK(it != moves.end() && it->openCornerDelta == 2);
}

TEST(ai_controllers, selection_and_horizon)
{
    MatchSession match(test::players(3), 98);
    std::vector<std::unique_ptr<PlayerController>> bots;
    for (auto type : {AIType::Random, AIType::Greedy, AIType::Heuristic})
        bots.push_back(makeAI(type, 98));
    std::set<RoundStage> stages;
    HeuristicWeights zero{};
    zero.immediatePoints = zero.objectiveDelta = zero.resourceDelta = zero.openCornerDelta = 0;
    zero.permanentResource = zero.goldPlayability = 0;
    const auto& game = match.game();
    while (game.phase() != Phase::Finished) {
        if (game.phase() == Phase::Place) {
            PlayerView view(game, game.actor());
            stages.insert(view.stage());
            auto all = MoveAnalyzer::analyzePlacements(view);
            CHECK(view.canRest() == all.empty());
            for (std::size_t k : {0, 1, 3}) {
                auto top = MoveAnalyzer::topPlacements(view, k);
                CHECK(top.size() == std::min(k, all.size()));
                for (std::size_t i = 0; i < top.size(); ++i) {
                    CHECK(top[i].card == all[i].card && top[i].side == all[i].side);
                    CHECK(top[i].where == all[i].where && top[i].score == all[i].score);
                }
            }
            for (const auto& m : MoveAnalyzer::analyzePlacements(view, zero))
                CHECK(m.score == (view.stage() == RoundStage::Final ? m.immediatePoints + m.objectiveDelta : 0));
        }
        CHECK(stepAutomatedMatch(match, bots));
    }
    CHECK(stages.size() == 3);
}

TEST(ai_controllers, final_draw_protects_public_win)
{
    for (unsigned seed : {34, 86, 242, 285, 291, 387, 428, 458, 480, 489}) {
        MatchSession match(test::players(1), seed);
        std::vector<std::unique_ptr<PlayerController>> bots;
        bots.push_back(makeAI(AIType::Heuristic));
        const auto& game = match.game();
        while (game.stage() != RoundStage::Final || game.phase() != Phase::Draw)
            CHECK(stepAutomatedMatch(match, bots));
        const auto saved = serializeRecord(match.toRecord());
        const auto moves = MoveAnalyzer::analyzeDraws(PlayerView(game, 0));
        CHECK(!moves.empty() && serializeRecord(match.toRecord()) == saved);
        CHECK(moves.front().source == DrawSource::ResourceDeck || moves.front().source == DrawSource::GoldDeck);
        runAutomatedMatch(match, bots);
        CHECK(game.result()->winners.front() == 0);
    }
}

TEST(ai_controllers, final_multiplayer_draw_is_neutral)
{
    MatchSession match(test::players(2), 7);
    std::vector<std::unique_ptr<PlayerController>> bots;
    bots.push_back(makeAI(AIType::Greedy));
    bots.push_back(makeAI(AIType::Random, 7));
    const auto& game = match.game();
    while (game.stage() != RoundStage::Final || game.phase() != Phase::Draw)
        CHECK(stepAutomatedMatch(match, bots));
    const auto draws = MoveAnalyzer::analyzeDraws(PlayerView(game, game.actor()));
    CHECK(!draws.empty());
    for (const auto& draw : draws) CHECK(draw.score == 0);
}

TEST(ai_controllers, final_draw_hidden_refill_and_empty_rows)
{
    // Tybor collects the two five-point cards, revealing #61 and #62.
    // #41 and #47 have the same back but different printed points.
    auto build = [](std::vector<CardId> gold) {
        gold.insert(gold.end(), {62, 61, 51, 60, 50});
        DeckOrder decks{{14, 15, 18, 13, 12, 31, 21, 11, 1}, gold};
        Game game(StandardCardFactory{}.createCatalog(), StandardObjectiveFactory{}.createCatalog(),
                  test::players(1), decks, std::make_unique<TyborAI>(), 7, RuleConfig{1, true});
        test::setup(game);
        test::playCard(game, test::front);
        CHECK(game.draw(0, DrawSource::ResourceDeck));
        CHECK(game.playRival());
        test::playCard(game);
        CHECK(game.stage() == RoundStage::Final && game.phase() == Phase::Draw);
        CHECK(game.market().deckSize(CardCategory::Resource) == 0);
        return game;
    };
    auto a = build({41, 47});
    auto b = build({47, 41});
    auto x = MoveAnalyzer::analyzeDraws(PlayerView(a, 0));
    auto y = MoveAnalyzer::analyzeDraws(PlayerView(b, 0));
    CHECK(x.size() == 5 && y.size() == x.size());
    for (std::size_t i = 0; i < x.size(); ++i) {
        CHECK(x[i].source == y[i].source && x[i].score == y[i].score);
        CHECK(x[i].tybor && y[i].tybor);
        CHECK(x[i].tybor->low == y[i].tybor->low && x[i].tybor->high == y[i].tybor->high);
    }
    auto empty = build({});
    for (auto move : MoveAnalyzer::analyzeDraws(PlayerView(empty, 0))) {
        auto copy = build({});
        CHECK(copy.draw(0, move.source) && copy.playRival());
        CHECK(move.tybor && move.tybor->low == move.tybor->high);
        CHECK(move.tybor->low == copy.result()->rows.back().total());
    }
}

TEST(ai_controllers, final_forecast_bounds)
{
    for (int i = 0; i < 18; ++i) {
        MatchConfig cfg;
        cfg.rules.rivalDifficulty = static_cast<RivalDifficulty>(i % 3);
        if (i % 2) cfg.expansion = expansions::ExpansionId::Chronicles;
        MatchSession match(test::players(1), 10000 + i, cfg);
        std::vector<std::unique_ptr<PlayerController>> bots;
        bots.push_back(makeAI(AIType::Heuristic));
        const auto& game = match.game();
        while (game.stage() != RoundStage::Final || game.phase() != Phase::Draw)
            CHECK(stepAutomatedMatch(match, bots));
        for (const auto& move : MoveAnalyzer::analyzeDraws(PlayerView(game, 0))) {
            auto branch = match.clone();
            CHECK(branch.draw(0, move.source) && branch.playRival());
            const auto& result = branch.game().result().value();
            const int actual = result.rows.back().total();
            CHECK(move.tybor && move.tybor->low <= actual && actual <= move.tybor->high);
            CHECK(move.tybor->guaranteedWin == (result.rows.front().total() > move.tybor->high));
        }
    }
}
