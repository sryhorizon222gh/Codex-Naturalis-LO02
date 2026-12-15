#include "core/game.hpp"
#include "test.hpp"

#include <algorithm>
#include <set>
#include <utility>

using namespace canopy;

namespace {

void finishSetup(Game& game)
{
    std::set<std::size_t> offered(game.publicGoals().begin(), game.publicGoals().end());
    while (game.phase() == Phase::Setup) {
        const auto seat = game.actor();
        CHECK(!game.setup(seat, Side::Front, 2));
        for (const auto goal : game.activePlayer().offeredGoals) {
            CHECK(offered.insert(goal).second);
        }
        CHECK(game.setup(seat, Side::Back, 0));
    }
}

void placeBack(Game& game)
{
    const auto seat = game.actor();
    const auto& player = game.activePlayer();
    const auto card = player.hand.front();
    const auto positions = player.board.legalPositions(game.catalog(), card, Side::Back);
    CHECK(!positions.empty());
    CHECK(game.place(seat, card, Side::Back, positions.front()));
}

void drawFirst(Game& game)
{
    for (const auto source : drawSources) {
        if (game.market().canDraw(source)) {
            CHECK(game.draw(game.actor(), source));
            return;
        }
    }
    CHECK(false);
}

std::size_t marketCount(const Market& market)
{
    auto total = market.deckSize(Kind::Field) + market.deckSize(Kind::Survey);
    for (const auto source : drawSources) {
        total += market.visible(source).has_value() ? 1 : 0;
    }
    return total;
}

void playWithPlayers(std::size_t number)
{
    auto catalog = makeCatalog();
    DeckOrder fixed{catalog.ids(Kind::Field), catalog.ids(Kind::Survey)};
    Game game(std::move(catalog), std::vector<std::string>(number, "Player"),
              std::move(fixed), 42, {2, 999, false});
    finishSetup(game);
    const auto first = game.actor();
    std::vector<int> turnCounts(number);
    CHECK(marketCount(game.market()) + number * 3 == 72);

    while (game.phase() != Phase::Finished) {
        CHECK(game.phase() == Phase::Place);
        const auto seat = game.actor();
        const auto before = game.activePlayer().hand;
        const auto marketBefore = marketCount(game.market());
        CHECK(!game.draw(seat, Source::FieldDeck));
        CHECK(!game.place((seat + 1) % number, before.front(), Side::Back, {1, 1}));
        CHECK(!game.place(seat, before.front(), Side::Back, {0, 0}));
        CHECK(game.activePlayer().hand == before);
        CHECK(marketCount(game.market()) == marketBefore);

        ++turnCounts[seat];
        const bool final = game.stage() == RoundStage::Final;
        placeBack(game);
        if (!final) {
            CHECK(game.phase() == Phase::Draw);
            CHECK(game.actor() == seat);
            CHECK(game.activePlayer().hand.size() == before.size() - 1);
            CHECK(!game.place(seat, before.back(), Side::Back, {1, 1}));
            drawFirst(game);
            CHECK(marketCount(game.market()) == marketBefore - 1);
        }
        CHECK(game.actor() == (seat + 1) % number);
    }
    CHECK(game.endReason() == EndReason::RoundLimit);
    CHECK(game.round() == 3);
    CHECK(game.actor() == first);
    CHECK(std::all_of(turnCounts.begin(), turnCounts.end(), [](int n) { return n == 3; }));
    const auto& result = *game.result();
    CHECK(result.rows.size() == number);
    for (const auto& row : result.rows) {
        CHECK(row.immediate == 0);
        CHECK(row.goals.size() == 3);
    }
    CHECK(!game.draw(first, Source::FieldA));
    CHECK(game.result()->winners == result.winners);
}

}  // namespace

void marketTests()
{
    const auto catalog = makeCatalog();
    const auto field = catalog.ids(Kind::Field);
    const auto survey = catalog.ids(Kind::Survey);
    Market market(catalog, {{field[0], field[1], field[2]}, {survey[0]}});
    CHECK(market.visible(Source::FieldA) == field[2]);
    CHECK(market.visible(Source::FieldB) == field[1]);
    CHECK(market.draw(Source::FieldA) == field[2]);
    CHECK(market.visible(Source::FieldA) == field[0]);
    CHECK(!market.canDraw(Source::FieldDeck));
    CHECK(!market.draw(Source::FieldDeck));
    CHECK(market.decksEmpty());
    CHECK(!market.draw(Source::SurveyB));
    CHECK(market.canDraw());
    CHECK(market.draw(Source::FieldB) == field[1]);
    CHECK(market.draw(Source::FieldA) == field[0]);
    CHECK(market.draw(Source::SurveyA) == survey[0]);
    CHECK(!market.canDraw());
    CHECK(!market.draw(static_cast<Source>(999)));

    bool rejected = false;
    try {
        Market duplicate(catalog, {{field[0], field[0]}, {}});
    } catch (const std::invalid_argument&) {
        rejected = true;
    }
    CHECK(rejected);
}

void multiplayerTests()
{
    for (const auto number : {2U, 3U, 4U}) {
        playWithPlayers(number);
    }

    // Both piles become empty after the second actor takes the last hidden card.
    auto catalog = makeCatalog();
    const auto field = catalog.ids(Kind::Field);
    const auto survey = catalog.ids(Kind::Survey);
    DeckOrder small{
        {field.begin(), field.begin() + 8}, {survey.begin(), survey.begin() + 4}
    };
    Game game(std::move(catalog), {"A", "B"}, std::move(small), 16, {8, 999, false});
    finishSetup(game);
    const auto first = game.actor();
    placeBack(game);
    CHECK(game.draw(first, Source::FieldDeck));
    CHECK(game.stage() == RoundStage::Regular);
    placeBack(game);
    CHECK(game.draw(game.actor(), Source::FieldDeck));
    CHECK(game.stage() == RoundStage::Final);
    CHECK(game.endReason() == EndReason::EmptyDecks);
    CHECK(game.market().canDraw());
    CHECK(game.actor() == first);
    placeBack(game);
    placeBack(game);
    CHECK(game.phase() == Phase::Finished);

    // Start with one non-scoring placement, then trigger by playing a positive front.
    auto scoringCatalog = makeCatalog();
    DeckOrder full{scoringCatalog.ids(Kind::Field), scoringCatalog.ids(Kind::Survey)};
    Game scoreGame(std::move(scoringCatalog), {"A", "B", "C"}, std::move(full), 9, {8, 1});
    finishSetup(scoreGame);
    placeBack(scoreGame);
    drawFirst(scoreGame);
    const auto second = scoreGame.actor();
    const auto fieldCard = scoreGame.activePlayer().hand.front();
    CHECK(scoreGame.place(second, fieldCard, Side::Front,
            scoreGame.activePlayer().board.legalPositions(scoreGame.catalog(), fieldCard, Side::Front).front()));
    drawFirst(scoreGame);
    CHECK(scoreGame.stage() == RoundStage::Closing);
    CHECK(scoreGame.endReason() == EndReason::ScoreTarget);
    placeBack(scoreGame);
    drawFirst(scoreGame);
    CHECK(scoreGame.stage() == RoundStage::Final);

    const std::vector<ResultRow> rows{
        {"A", 4, {{"goal", 1, 1}}}, {"B", 3, {{"goal", 1, 2}}}, {"C", 3, {{"goal", 1, 2}}}
    };
    CHECK((winners(rows, false) == std::vector<std::size_t>{1, 2}));
    CHECK((winners({rows[0], rows[1]}, true) == std::vector<std::size_t>{0, 1}));
    CHECK((winners({rows[0], {"Rival", 6, {}}}, true) == std::vector<std::size_t>{1}));
    CHECK((winners({rows[0], {"Rival", 4, {}}}, true) == std::vector<std::size_t>{0}));
}

void soloTests()
{
    const auto catalog = makeCatalog();
    const auto fields = catalog.ids(Kind::Field);
    const auto surveys = catalog.ids(Kind::Survey);
    Market sample(catalog, {{fields.front()}, {surveys.front(), surveys.back()}});
    Rival visits;
    CHECK(chooseRivalDraw(catalog, sample, visits) == Source::SurveyA);
    visits.habitatVisits[3] = 1;
    CHECK(chooseRivalDraw(catalog, sample, visits) == Source::SurveyB);
    visits.habitatVisits[0] = 2;
    CHECK(chooseRivalDraw(catalog, sample, visits) == Source::SurveyA);
    CHECK(!chooseRivalDraw(catalog, Market(catalog, {}), visits));

    Rival experienced;
    experienced.habitatVisits.fill(2);
    const Market fieldReserve(catalog, {{fields[0], fields[1], fields[2]}, {}});
    CHECK(chooseRivalDraw(catalog, fieldReserve, experienced) == Source::FieldDeck);
    const Market surveyReserve(catalog, {{}, {surveys[0], surveys[1], surveys[2]}});
    CHECK(chooseRivalDraw(catalog, surveyReserve, experienced) == Source::SurveyDeck);
    CHECK(chooseRivalDraw(catalog, sample, experienced) == Source::SurveyA);

    Game game({"Sam"}, 8);
    finishSetup(game);
    CHECK(!game.playRival());
    int rivalTurns = 0;
    int humanTurns = 0;
    while (game.phase() != Phase::Finished) {
        placeBack(game);
        ++humanTurns;
        if (game.phase() == Phase::Draw) {
            drawFirst(game);
        }
        CHECK(game.phase() == Phase::Rival);
        const auto before = marketCount(game.market());
        const auto result = game.playRival();
        CHECK(result);
        CHECK(result.card);
        CHECK(result.source);
        ++rivalTurns;
        CHECK(marketCount(game.market()) == before - 1);
        CHECK(game.rival()->drafted.size() == static_cast<std::size_t>(rivalTurns));
    }
    CHECK(humanTurns == rivalTurns);
    CHECK(game.result()->rows.size() == 2);
    CHECK(game.result()->rows[1].total() == game.rival()->points);
}
