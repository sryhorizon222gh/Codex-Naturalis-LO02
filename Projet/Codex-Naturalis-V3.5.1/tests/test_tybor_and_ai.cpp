#include "achievements/tracker.hpp"
#include <sstream>
#include "fixtures.hpp"

namespace codex {
void showResult(std::ostream&, const Game&);
void rivalTurn(std::ostream&, const Game&, std::size_t);
}

using namespace test;
using Level = RivalDifficulty;
using Decision = RivalDecision;

TEST(tybor_ai, starting_resources)
{
    auto c = StandardCardFactory{}.createCatalog();
    for (auto level : {Level::Easy, Level::Standard, Level::Hard}) {
        TyborAI ai(level);
        auto decks = shuffledDeckOrder(c, 1);
        ai.prepare(c, decks);
        const unsigned expected = level == Level::Easy ? 2 : 4;
        CHECK(ai.draftedCards().size() == expected && decks.resource.size() == 40-expected);
        CHECK(ai.score() == (level == Level::Hard ? 4 : 0));
        std::set<Kingdom> distinct;
        for (int id : ai.draftedCards()) {
            auto k = c.at(id).kingdom().value();
            CHECK(distinct.insert(k).second && ai.resources().count(toSymbol(k)) == 1);
        }
        DeckOrder shortDeck{{1,2,3,4}, {}};
        THROWS(std::invalid_argument, ai.prepare(c, shortDeck));
    }
}

TEST(tybor_ai, priorities)
{
    auto c = StandardCardFactory{}.createCatalog();
    auto goals = StandardObjectiveFactory{}.createCatalog();
    TyborAI ai;
    auto choose = [&](int gold, int goal, Decision expected, bool resource = true) {
        Market m(c, {resource ? std::vector<int>{11} : std::vector<int>{}, {gold}});
        auto moves = ai.takeTurn(c, m, goals, {goal});
        CHECK(moves.size() == 1 && moves.front().decision == expected);
        CHECK(moves.front().cardId == (expected == Decision::Resource ? 11 : gold));
        CHECK(!moves.front().points && ai.draftedCards().back() == moves.front().cardId);
    };
    choose(50, 95, Decision::FivePoint);
    ResourceBag cost;
    cost.add(Symbol::Plant, 6);
    c.add(std::make_unique<GoldCard>(200, "Six", Kingdom::Plant, Face{}, Face{},
                                     cost, std::make_unique<FlatBonus>(6)));
    choose(200, 95, Decision::FivePoint);
    choose(41, 95, Decision::ObjectiveMatch);
    choose(41, 102, Decision::ObjectiveMatch);
    choose(41, 87, Decision::ObjectiveMatch);
    choose(41, 96, Decision::Resource);
    choose(41, 96, Decision::Fallback, false);
    Market empty(c, {});
    CHECK(ai.takeTurn(c, empty, goals, {}).empty());
}

TEST(tybor_ai, printed_only)
{
    auto c = StandardCardFactory{}.createCatalog();
    auto goals = StandardObjectiveFactory{}.createCatalog();
    TyborAI ai;
    Market resources(c, {{1,2,3,4,5,21}, {}});
    for (int i = 0; i < 3; ++i) CHECK(ai.takeTurn(c, resources, goals, {}).size() == 2);
    const auto before = ai.resources();
    const auto drafted = ai.draftedCards();
    for (auto [id, points] : std::map<int,int>{{41,1}, {44,2}, {50,5}}) {
        Market m(c, {{11}, {id}});
        int prior = ai.score();
        auto moves = ai.takeTurn(c, m, goals, {95});
        CHECK(moves.size() == 1 && moves[0].decision == Decision::Score && moves[0].cardId == id);
        CHECK(moves[0].points == points && ai.score() == prior+points);
        CHECK(ai.resources() == before && ai.draftedCards() == drafted);
    }
}

namespace {
struct StubRivalStrategy final : RivalStrategy {
    bool deck = false;
    bool winTie = false;
    bool prepared = false;
    int turns = 0;
    int points = 0;
    mutable int reads = 0;
    mutable bool compared = false;
    ResourceBag bag;
    std::vector<int> ids;

    std::string name() const override { return "Guest"; }
    std::string difficultyLabel() const override { return "Test"; }
    void prepare(const CardCatalog&, DeckOrder&) override { prepared = true; }
    std::vector<RivalMove> takeTurn(const CardCatalog&, Market&, const ObjectiveCatalog&,
                                    const std::vector<int>&) override
    {
        ++turns;
        if (deck) return {{DrawSource::ResourceDeck, 11, {}, 2}};
        return {};
    }
    int score() const override { ++reads; return points; }
    int startingScore() const override { return 0; }
    const ResourceBag& resources() const override { return bag; }
    const std::vector<int>& draftedCards() const override { return ids; }
    bool winsTie(int human, int opponent) const override
    {
        compared = human == 0 && opponent == 0;
        return winTie;
    }
};

Game solo(std::unique_ptr<RivalStrategy> rival, bool freeGold = false, std::string name = "P0")
{
    auto c = StandardCardFactory{}.createCatalog();
    DeckOrder decks{{1,2,3,4,5,11,21,31}, {41,42,43}};
    if (freeGold) {
        decks.gold.clear();
        for (int i = 101; i <= 110; ++i) {
            c.add(std::make_unique<GoldCard>(i, "Five", Kingdom::Plant, Face{}, Face{},
                                            ResourceBag{}, std::make_unique<FlatBonus>(5)));
            decks.gold.push_back(i);
        }
    }
    ObjectiveCatalog goals;
    for (int i = 1; i <= 4; ++i)
        goals.add(std::make_unique<SymbolCountObjective>(i, Symbol::Quill, 100));
    return Game(std::move(c), std::move(goals), {{name, PawnColor::Red}}, decks, std::move(rival), 7);
}
}  // namespace

TEST(tybor_ai, custom_rival)
{
    auto stub = std::make_unique<StubRivalStrategy>();
    auto* observer = stub.get();
    THROWS(std::invalid_argument, solo(std::make_unique<StubRivalStrategy>(), false, " Guest "));
    auto g = solo(std::move(stub));
    CHECK(observer->prepared);
    setup(g);
    finish(g);
    CHECK(observer->turns == g.round() && observer->reads > 0 && observer->compared);
    CHECK(g.result()->decidedByTieBreaker && g.result()->winners == std::vector<std::size_t>{0});

    achievements::AchievementTracker tracker;
    tracker.beginMatch(g);
    CHECK(tracker.profile().stat(achievements::StatKey::TyborWinsStandard) == 0);
    std::ostringstream result;
    showResult(result, g);
    CHECK(result.str().find("P0 wins ties.") != std::string::npos);

    auto tied = std::make_unique<StubRivalStrategy>();
    tied->winTie = true;
    auto loss = solo(std::move(tied), false, "Tybor");
    setup(loss);
    finish(loss);
    CHECK(loss.result()->decidedByTieBreaker && loss.result()->winners.front() == 1);
    tracker.beginMatch(loss);
    CHECK(!tracker.profile().isUnlocked("monks_privilege"));

    auto hidden = std::make_unique<StubRivalStrategy>();
    hidden->deck = true;
    auto draw = solo(std::move(hidden));
    setup(draw);
    while (draw.phase() != Phase::Rival) advance(draw);
    auto start = draw.events().size();
    CHECK(draw.playRival());
    std::ostringstream echo;
    rivalTurn(echo, draw, start);
    CHECK(echo.str().find("Guest drew a hidden card from ") == 0);
    CHECK(echo.str().find("+2 pts") != std::string::npos && echo.str().find("rested") == std::string::npos);

    auto stronger = std::make_unique<StubRivalStrategy>();
    stronger->points = 5;
    auto* strongObs = stronger.get();
    auto g2 = solo(std::move(stronger));
    setup(g2);
    finish(g2);
    CHECK(!strongObs->compared && !g2.result()->decidedByTieBreaker);
    CHECK(g2.result()->winners == std::vector<std::size_t>{1});
}

TEST(tybor_ai, solo_outcomes)
{
    auto scoring = solo(std::make_unique<TyborAI>(), true);
    setup(scoring);
    finish(scoring);
    CHECK(scoring.rival()->score() >= 20 && scoring.endReason() == EndReason::ScoreTarget);
    for (bool win : {false, true}) {
        auto c = StandardCardFactory{}.createCatalog();
        DeckOrder order{{8,9,10,4,5,11,21,31}, {60,70,80}};
        ObjectiveCatalog goals;
        for (int i = 1; i <= 4; ++i)
            goals.add(std::make_unique<SymbolCountObjective>(i, Symbol::Quill, 100));
        Game g(std::move(c), std::move(goals), players(1), order, std::make_unique<TyborAI>(), 7);
        setup(g);
        if (win) playCard(g, front);
        finish(g);
        const auto& r = *g.result();
        CHECK(r.rows[0].total() == (win ? 1 : 0) && r.rows[1].total() == 0);
        CHECK(!r.sharedVictory && r.decidedByTieBreaker == !win);
        CHECK(r.winners == std::vector<std::size_t>{win ? 0U : 1U});
    }
}

TEST(tybor_ai, full_solo_games)
{
    for (auto level : {Level::Easy, Level::Standard, Level::Hard}) {
        for (int seed = 0; seed < 50; ++seed) {
            Game g(players(1), seed, {20, true, level});
            setup(g);
            finish(g);
            const auto& r = *g.result();
            CHECK(r.rows.size() == 2 && r.rows[1].isRival && r.rows[1].total() == g.rival()->score());
            CHECK(r.winners == std::vector<std::size_t>{r.rows[0].total() > r.rows[1].total() ? 0U : 1U});
            CHECK(!r.sharedVictory && r.decidedByTieBreaker == (r.rows[0].total() == r.rows[1].total()));
        }
    }
}

TEST(tybor_ai, portable_shuffle)
{
    auto order = shuffledDeckOrder(StandardCardFactory{}.createCatalog(), 42);
    order.resource.resize(5);
    order.gold.resize(5);
    CHECK(order.resource == std::vector<int>({15, 28, 20, 16, 21}));
    CHECK(order.gold == std::vector<int>({77, 65, 72, 57, 47}));
    CHECK(Game(players(4), 42).firstPlayer() == 1);
}
