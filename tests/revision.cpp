#include "core/game.hpp"
#include "test.hpp"

#include <algorithm>
#include <array>
#include <utility>

using namespace canopy;

namespace {

template<class T>
int occurrences(const Game& game)
{
    return static_cast<int>(std::count_if(game.events().begin(), game.events().end(),
        [](const GameEvent& event) { return std::holds_alternative<T>(event); }));
}

void start(Game& game)
{
    CHECK(!game.setup(0, static_cast<Side>(5), 0));
    CHECK(game.events().size() == 1);
    while (game.phase() == Phase::Setup) {
        CHECK(game.setup(game.actor(), Side::Back, 0));
    }
    CHECK(std::get<GameStarted>(game.events().front()).first == game.actor());
}

void stall()
{
    // Sealed camps leave no possible move even with a full hand and market.
    const auto original = makeCatalog();
    std::vector<Card> cards;
    for (auto kind : {Kind::Base, Kind::Field, Kind::Survey}) {
        for (auto id : original.ids(kind)) {
            auto card = original.at(id);
            if (kind == Kind::Base) {
                for (auto& face : card.faces) face.ports.fill(Symbol::Closed);
            }
            cards.push_back(std::move(card));
        }
    }
    Game game(Catalog(std::move(cards)), {"A", "B", "C"}, std::nullopt, 42);
    start(game);
    for (int seat = 0; seat < 3; ++seat) {
        CHECK(!game.endReason());
        CHECK(game.canRest());
        CHECK(game.rest(game.actor()));
    }
    CHECK(game.phase() == Phase::Finished);
    CHECK(game.endReason() == EndReason::Stalemate);
    CHECK(occurrences<PlayerRested>(game) == 3);
    CHECK(occurrences<FinalRoundStarted>(game) == 0);
}

void simultaneousTriggers()
{
    auto catalog = makeCatalog();
    auto field = catalog.ids(Kind::Field);
    auto survey = catalog.ids(Kind::Survey);
    field.resize(7); // two slots, four dealt, one hidden
    survey.resize(4);
    Game game(std::move(catalog), {"A", "B"}, DeckOrder{field, survey}, 31, {1, 1, true});
    start(game);
    const auto first = game.actor();
    const auto& player = game.activePlayer();
    const auto card = player.hand.front();
    const auto previews = player.board.previews(game.catalog(), card, Side::Front);
    CHECK(!previews.empty());
    const auto& [where, preview] = previews.front();
    const auto offset = game.events().size();
    CHECK(!game.rest(first));
    CHECK(!game.place(first, card, static_cast<Side>(6), where));
    CHECK(!game.place(first, card, Side::Front, {0, 0}));
    CHECK(game.events().size() == offset);
    CHECK(game.place(first, card, Side::Front, where));
    CHECK(player.immediate == preview.points && player.immediate > 0);
    CHECK(player.board.visible(game.catalog()) == preview.after);
    CHECK(std::get<CardPlaced>(game.events().at(offset)).card == card);
    CHECK(std::holds_alternative<CornerCovered>(game.events().at(offset + 1)));
    CHECK(std::get<PointsEarned>(game.events().back()).points == player.immediate);
    CHECK(game.draw(first, Source::FieldDeck));
    CHECK(game.market().decksEmpty());
    CHECK(game.stage() == RoundStage::Closing);
    CHECK(game.endReason() == EndReason::ScoreTarget);
    CHECK(game.phase() == Phase::Place);
    for (int i = 0; i < 3; ++i) {
        const auto seat = game.actor();
        const auto id = game.activePlayer().hand.front();
        const auto coord = game.activePlayer().board.legalPositions(game.catalog(), id, Side::Back).at(0);
        CHECK(game.place(seat, id, Side::Back, coord));
        CHECK(game.phase() == Phase::Draw);
        const std::array<Source, 3> slots{Source::FieldA, Source::FieldB, Source::SurveyA};
        CHECK(game.draw(seat, slots[i]));
    }
    CHECK(game.phase() == Phase::Finished);
    CHECK(game.round() == 2);
    CHECK(occurrences<EndTriggered>(game) == 1);
    CHECK(occurrences<FinalRoundStarted>(game) == 1);
    CHECK(occurrences<CardPlaced>(game) == 4 && occurrences<CardDrawn>(game) == 4);
    CHECK(occurrences<GameFinished>(game) == 1);
    const auto snapshot = game.events().size();
    const auto winnersBefore = game.result()->winners;
    CHECK(!game.place(first, card, Side::Front, where));
    CHECK(!game.draw(first, Source::SurveyB));
    CHECK(!game.rest(first));
    CHECK(game.events().size() == snapshot);
    CHECK(std::get<GameFinished>(game.events().back()).winners == winnersBefore);
}

void lastSeatTriggers()
{
    // The last action simultaneously hits the score target, both decks and the cap.
    auto catalog = makeCatalog();
    auto field = catalog.ids(Kind::Field);
    auto survey = catalog.ids(Kind::Survey);
    field.resize(8);
    survey.resize(4);
    Game game(std::move(catalog), {"A", "B"}, DeckOrder{field, survey}, 12, {1, 1, true});
    start(game);
    for (auto side : {Side::Back, Side::Front}) {
        const auto id = game.activePlayer().hand.front();
        const auto where = game.activePlayer().board.legalPositions(game.catalog(), id, side).at(0);
        CHECK(game.place(game.actor(), id, side, where));
        CHECK(game.draw(game.actor(), Source::FieldDeck));
    }
    CHECK(game.market().decksEmpty());
    CHECK(game.endReason() == EndReason::ScoreTarget);
    CHECK(game.stage() == RoundStage::Final && game.round() == 2);
    CHECK(occurrences<EndTriggered>(game) == 1);
    CHECK(occurrences<FinalRoundStarted>(game) == 1);
}

void resourcesAndGoals()
{
    using S = Symbol;
    Face camp{{S::Fern, S::Rain, S::Track, S::Blank}, S::Wind};
    Face survey{{S::Blank, S::Sketch, S::Blank, S::Blank},
                S::Clay, 2, Bonus::Evidence, S::Track, 1, 1};
    Face open{{S::Blank, S::Blank, S::Blank, S::Blank}, S::Rain};
    Catalog catalog({{1, "Base", Kind::Base, S::Wind, {camp, camp}},
                     {2, "Survey", Kind::Survey, S::Fern, {survey, open}},
                     {3, "Field", Kind::Field, S::Rain, {open, open}}});
    Board board;
    board.start(catalog, 1, Side::Front);
    const auto lost = board.inspect(catalog, 2, Side::Front, {1, 1});
    CHECK(lost && lost.points == 2 && count(lost.after, S::Track) == 0);
    const auto placed = board.place(catalog, 2, Side::Front, {-1, -1});
    CHECK(placed && placed.points == 3);
    CHECK(count(placed.after, S::Fern) == 0);
    CHECK(count(placed.after, S::Wind) == 1);
    CHECK(board.place(catalog, 3, Side::Back, {1, 1}));
    CHECK(count(board.visible(catalog), S::Track) == 0 && placed.points == 3);

    HabitatPattern pattern{{{{0, 0}, S::Wind}, {{-1, -1}, S::Fern}, {{1, 1}, S::Rain}}};
    const Goal a{"A", "A", 5, {}, {pattern, pattern}};
    const Goal b{"B", "B", 2, {}, {pattern}};
    CHECK(scoreGoal(catalog, board, a).points == 5);
    CHECK(scoreGoal(catalog, board, b).points == 2);
}

// Exercise every preset through a complete game, with and without reading events.
std::vector<int> simulate(unsigned seed, int count, RuleConfig rules, bool observe)
{
    Game game(std::vector<std::string>(count, "Test"), seed, rules);
    start(game);
    std::size_t cursor = 0;
    std::vector<int> totals(game.scores().size());
    std::vector<int> trace;
    for (int step = 0; step < 200; ++step) {
        if (observe) {
            while (cursor < game.events().size()) {
                const auto& event = game.events()[cursor++];
                if (auto points = std::get_if<PointsEarned>(&event)) {
                    totals.at(points->seat) += points->points;
                }
                if (auto change = std::get_if<ResourceChanged>(&event)) {
                    CHECK(change->after == game.playerAt(change->seat).board.visible(game.catalog()));
                }
            }
        }
        if (game.phase() == Phase::Finished) {
            CHECK(game.endReason());
            for (const auto& row : game.result()->rows) trace.push_back(row.total());
            if (observe) {
                const auto scores = game.scores();
                for (std::size_t i = 0; i < scores.size(); ++i) CHECK(scores[i].immediate == totals[i]);
                CHECK(occurrences<GameFinished>(game) == 1);
            }
            return trace;
        }
        const auto seat = game.actor();
        trace.push_back(static_cast<int>(seat));
        if (game.phase() == Phase::Rival) {
            CHECK(game.playRival());
        } else if (game.phase() == Phase::Draw) {
            for (const auto source : drawSources) {
                if (game.market().canDraw(source)) {
                    const auto result = game.draw(seat, source);
                    CHECK(result && result.card);
                    trace.push_back(*result.card);
                    break;
                }
            }
        } else {
            const auto& player = game.activePlayer();
            const auto card = player.hand.front();
            auto side = Side::Front;
            auto options = player.board.previews(game.catalog(), card, side);
            if (options.empty()) {
                side = Side::Back;
                options = player.board.previews(game.catalog(), card, side);
            }
            CHECK(!options.empty());
            const auto& [where, preview] = options.front();
            const auto placed = game.place(seat, card, side, where);
            CHECK(placed && placed.points == preview.points);
            CHECK(preview.after == player.board.visible(game.catalog()));
            trace.insert(trace.end(), {card, where.x, where.y, placed.points});
        }
    }
    throw std::runtime_error("Game failed to terminate");
}

}  // namespace

void revisionTests()
{
    auto quick = RuleConfig::quick();
    CHECK(quick.scoreTarget(false) == 20);
    quick.atlas = true;
    CHECK(quick.scoreTarget(false) == 12 && quick.scoreTarget(true) == 20);
    Game solo({"A"}, 12, quick);
    Game multi({"A", "B"}, 12, quick);
    CHECK(solo.objectivesTable()[2].points == 4 && multi.objectivesTable()[2].points == 2);
    CHECK(solo.catalog().at(74).face(Side::Front).nativeNeeded == 4);
    CHECK(multi.catalog().at(74).face(Side::Front).nativeNeeded == 3);

    // A mirrored Wet Transect, then both orientations sharing the same camp.
    const auto& catalog = multi.catalog();
    Board board;
    board.start(catalog, 18, Side::Back);
    CHECK(board.place(catalog, 2, Side::Back, {1,-1}));
    CHECK(board.place(catalog, 36, Side::Back, {-1,1}));
    CHECK(scoreGoal(catalog, board, multi.objectivesTable()[7]).points == 5);
    CHECK(scoreGoal(catalog, board, solo.objectivesTable()[7]).points == 0);
    CHECK(board.place(catalog, 3, Side::Back, {-1,-1}));
    CHECK(board.place(catalog, 37, Side::Back, {1,1}));
    CHECK(scoreGoal(catalog, board, multi.objectivesTable()[7]).points == 5);
    stall();
    simultaneousTriggers();
    lastSeatTriggers();
    resourcesAndGoals();
    for (int count = 1; count <= 4; ++count) {
        for (auto rules : {RuleConfig::classic(), RuleConfig::quick()}) {
            for (unsigned seed = 0; seed < 10; ++seed) {
                CHECK(simulate(seed, count, rules, false) == simulate(seed, count, rules, true));
            }
        }
    }
}
