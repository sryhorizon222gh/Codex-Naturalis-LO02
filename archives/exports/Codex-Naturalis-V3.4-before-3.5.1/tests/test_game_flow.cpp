#include "fixtures.hpp"

using namespace test;

TEST(game_flow, invalid_configuration)
{
    for (int n : {0, 5}) THROWS(std::invalid_argument, Game(players(n), 1));
    for (auto name : {"", "  \t", "Tybor", " tybor "})
        THROWS(std::invalid_argument, Game({{name, PawnColor::Blue}}, 1));
    auto p = players(2);
    p[1].name = "p0";
    THROWS(std::invalid_argument, Game(p, 1));
    p = players(2);
    p[1].color = p[0].color;
    THROWS(std::invalid_argument, Game(p, 1));
    THROWS(std::invalid_argument, Game(players(2), 1, {0}));
    THROWS(std::invalid_argument, Game(StandardCardFactory{}.createCatalog(),
        StandardObjectiveFactory{}.createCatalog(), players(1), {}, nullptr, 1));
    THROWS(std::invalid_argument, Game(StandardCardFactory{}.createCatalog(),
        StandardObjectiveFactory{}.createCatalog(), players(2), {}, std::make_unique<TyborAI>(), 1));
}

TEST(game_flow, opening)
{
    std::set<std::size_t> first;
    for (int seed = 0; seed < 48; ++seed) first.insert(Game(players(4), seed).firstPlayer());
    CHECK(first == std::set<std::size_t>{0,1,2,3});
    Game g(players(4), 9);
    CHECK(std::get<GameStarted>(g.events().front()).first == g.firstPlayer());
    for (std::size_t i = 0; i < 4; ++i) {
        CHECK(g.phase() == Phase::SetupStarter && g.actor() == i && g.publicObjectives().empty());
        for (int j = 0; j < 4; ++j)
            CHECK(g.playerAt(j).hand().empty() && g.playerAt(j).offeredObjectives().empty());
        CHECK(!g.chooseSecretObjective(i, 0) && !g.place(i, 1, back, {1,1}));
        CHECK(!g.chooseStarterSide((i+1)%4, front));
        CHECK(g.chooseStarterSide(i, back));
        CHECK(std::get<StarterPlaced>(g.events().at(i+1)).seat == i);
    }
    CHECK(g.publicObjectives().size() == 2);
    CHECK(std::get<ObjectivesRevealed>(g.events().back()).objectives == g.publicObjectives());
    std::set<int> seen(g.publicObjectives().begin(), g.publicObjectives().end());
    CHECK(seen.size() == 2);
    for (std::size_t i = 0; i < 4; ++i) {
        const auto& p = g.playerAt(i);
        CHECK(g.phase() == Phase::SetupObjective && g.actor() == i);
        CHECK(p.hand().size() == 3 && p.offeredObjectives().size() == 2);
        CHECK(std::count_if(p.hand().begin(), p.hand().end(), [](int id){ return id <= 40; }) == 2);
        CHECK(std::count_if(p.hand().begin(), p.hand().end(), [](int id){ return id > 40 && id <= 80; }) == 1);
        for (int id : p.offeredObjectives()) CHECK(seen.insert(id).second);
        CHECK(!g.chooseSecretObjective((i+1)%4, 0) && !g.chooseSecretObjective(i, 2));
        CHECK(!g.place(i, p.hand()[0], back, {1,1}));
        int choice = p.offeredObjectives()[1];
        CHECK(g.chooseSecretObjective(i, 1) && p.secretObjective() == choice);
    }
    CHECK(g.phase() == Phase::Place && g.actor() == g.firstPlayer());
    CHECK(!g.canRest() && !g.rest(g.actor()));
}

namespace {
void conserved(const Game& g, int n)
{
    std::set<int> ids;
    for (int i = 0; i < n; ++i) {
        const auto& p = g.playerAt(i);
        for (int id : p.hand()) CHECK(ids.insert(id).second);
        for (const auto& t : p.board())
            if (t.cardId <= 80) CHECK(ids.insert(t.cardId).second);
    }
    auto market = g.market();
    for (auto s : kAllDrawSources)
        while (auto id = market.draw(s)) CHECK(ids.insert(*id).second);
    CHECK(ids.size() == 80);
}

// One spare resource after dealing. The first draw can empty both decks.
Game small(int n, bool blocked = false, int spare = 1)
{
    CardCatalog c;
    ObjectiveCatalog goals;
    DeckOrder decks;
    Face start, scoring;
    if (blocked) for (auto& corner : start.corners) corner.visible = false;
    scoring.centerSymbols = {Symbol::Plant};
    for (int i = 1; i <= n; ++i)
        c.add(std::make_unique<StarterCard>(80+i, "Start", start, start));
    for (int i = 1; i <= 2*n+2+spare; ++i) {
        decks.resource.push_back(i);
        c.add(std::make_unique<ResourceCard>(i, "Points", Kingdom::Fungi, Face{}, Face{}, 3));
    }
    for (int i = 41; i <= 42+n; ++i) {
        decks.gold.push_back(i);
        c.add(std::make_unique<GoldCard>(i, "Plant", Kingdom::Plant, scoring, Face{},
                                        ResourceBag{}, std::make_unique<FlatBonus>(0)));
    }
    for (int i = 1; i <= 2*n+2; ++i)
        goals.add(std::make_unique<SymbolCountObjective>(i, Symbol::Plant, 1, 1));
    return Game(std::move(c), std::move(goals), players(n), decks, nullptr, 3, {3});
}
}  // namespace

TEST(game_flow, complete_games_and_replay)
{
    std::set<std::vector<int>> openings;
    for (int n : {2,3,4}) for (int seed : {1,2,3}) {
        RuleConfig rules{20, seed != 2};
        Game g(players(n), seed, rules), replay(players(n), seed, rules);
        setup(g);
        setup(replay);
        openings.insert(g.activePlayer().hand());
        std::vector<int> turns(n);
        int finalTurns = 0, finalDraws = 0;
        while (g.phase() != Phase::Finished) {
            conserved(g, n);
            CHECK(g.actor() == replay.actor() && g.phase() == replay.phase());
            CHECK(g.activePlayer().hand() == replay.activePlayer().hand());
            const auto stage = g.stage();
            const auto seat = g.actor();
            const auto index = g.events().size();
            const bool placing = g.phase() == Phase::Place;
            if (placing) ++turns[seat];
            if (stage == RoundStage::Final) {
                if (placing) ++finalTurns;
                else ++finalDraws;
            }
            advance(g);
            advance(replay);
            CHECK(g.stage() >= stage && g.events().size() == replay.events().size());
            for (auto j = index; j < g.events().size(); ++j)
                CHECK(g.events()[j].index() == replay.events()[j].index());
            if (placing) {
                auto move = std::get<CardPlaced>(g.events().at(index));
                auto other = std::get<CardPlaced>(replay.events().at(index));
                CHECK(move.seat == seat && move.card == other.card && move.where == other.where);
                CHECK(std::holds_alternative<CornerCovered>(g.events().at(index+1)));
            } else CHECK(std::get<CardDrawn>(g.events().at(index)).seat == seat);
        }
        conserved(g, n);
        CHECK(finalTurns == n && (rules.drawOnFinalRound || !finalDraws));
        CHECK(g.endReason() == EndReason::EmptyDecks);
        CHECK(std::get<GameFinished>(g.events().back()).winners == g.result()->winners);
        CHECK(g.result()->winners == replay.result()->winners);
        for (int i = 0; i < n; ++i) {
            CHECK(turns[i] == turns[0]);
            CHECK(g.result()->rows[i].total() == replay.result()->rows[i].total());
        }
    }
    CHECK(openings.size() > 1);
}

TEST(game_flow, triggers)
{
    for (int spare : {1, 4}) {
        auto g = small(2, false, spare);
        setup(g);
        playCard(g, front);
        CHECK(g.draw(g.actor(), DrawSource::ResourceDeck));
        CHECK(g.market().decksEmpty() == (spare == 1));
        CHECK(g.stage() == RoundStage::Closing && g.endReason() == EndReason::ScoreTarget);
        advance(g);
        advance(g);
        CHECK(g.stage() == RoundStage::Final && g.round() == 2);
        finish(g);
    }
    auto g = small(2, false, 4);
    setup(g);
    advance(g);
    advance(g);
    CHECK(g.stage() == RoundStage::Regular);
    playCard(g, front);
    advance(g);
    CHECK(g.stage() == RoundStage::Final && g.actor() == g.firstPlayer() && g.round() == 2);
    CHECK(g.endReason() == EndReason::ScoreTarget);
    finish(g);
}

TEST(game_flow, rankings)
{
    for (int n : {2,3}) {
        auto g = small(n);
        setup(g);
        finish(g);
        CHECK(g.result()->sharedVictory && !g.result()->decidedByTieBreaker);
        CHECK(g.result()->winners.size() == std::size_t(n));
    }
    auto g = small(2);
    setup(g);
    playCard(g, front);
    advance(g);
    const auto winner = g.actor();
    CHECK(g.place(winner, g.activePlayer().hand().back(), front, {1,1}));
    finish(g);
    const auto& r = *g.result();
    CHECK(r.rows[0].total() == 3 && r.rows[1].total() == 3);
    CHECK(r.rows[winner].objectivePoints() == 3 && r.rows[1-winner].objectivePoints() == 0);
    CHECK(r.decidedByTieBreaker && !r.sharedVictory && r.winners == std::vector<std::size_t>{winner});
}

TEST(game_flow, blocked_players)
{
    auto g = small(2, true);
    setup(g);
    for (int i = 0; i < 2; ++i) CHECK(g.canRest() && g.rest(g.actor()));
    CHECK(g.phase() == Phase::Finished && g.endReason() == EndReason::Stalemate);

    auto shortHand = small(2, true);
    setup(shortHand);
    // Normal draws keep hands full. Use the mutable underlying player's public mutator.
    auto& p = const_cast<Player&>(shortHand.activePlayer());
    CHECK(p.removeFromHand(p.hand().front()));
    CHECK(shortHand.rest(shortHand.actor()) && shortHand.phase() == Phase::Draw);
    advance(shortHand);
    CHECK(p.hand().size() == 3);
}
