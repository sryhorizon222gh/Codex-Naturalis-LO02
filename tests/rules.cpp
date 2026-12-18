#include "core/board.hpp"
#include "core/scoring.hpp"
#include "test.hpp"

using namespace canopy;

namespace {

Catalog exampleCatalog()
{
    using S = Symbol;
    const Face camp{{S::Fern, S::Rain, S::Track, S::Closed}, S::Wind};
    const Face station{{S::Blank, S::Sketch, S::Blank, S::Blank}, S::Clay, 2};
    const Face back{{S::Blank, S::Blank, S::Blank, S::Blank}, S::Rain};
    const Face survey{{S::Blank, S::Blank, S::Track, S::Blank},
                      S::Fern, 1, Bonus::Evidence, S::Track, {S::Blank, S::Blank}, {1, 1, 0, 0}};

    return Catalog({
        {1, "Camp", Kind::Base, S::Wind, {camp, back}},
        {2, "Station", Kind::Field, S::Clay, {station, back}},
        {3, "Survey", Kind::Survey, S::Fern, {survey, back}},
        {4, "Other Station", Kind::Field, S::Rain, {station, back}}
    });
}

}  // namespace

void boardTests()
{
    const auto catalog = exampleCatalog();
    Board board;
    CHECK(!board.place(catalog, 2, Side::Front, {1, 1}));
    board.start(catalog, 1, Side::Front);

    CHECK(count(board.visible(catalog), Symbol::Fern) == 1);
    CHECK(board.legalPositions(catalog, 2, Side::Front).size() == 3);
    CHECK(!board.place(catalog, 2, Side::Back, {-1, 1}));
    CHECK(!board.place(catalog, 2, Side::Front, {1, 0}));
    CHECK(!board.place(catalog, 2, Side::Front, {0, 0}));
    CHECK(board.tiles().size() == 1);

    const auto survey = board.place(catalog, 3, Side::Front, {1, 1});
    CHECK(survey);
    CHECK(survey.points == 1);
    CHECK(survey.covered.size() == 1);
    CHECK(board.tiles().at({0, 0}).covered.test(2));
    CHECK(count(board.visible(catalog), Symbol::Track) == 1);
    Board noFern;
    noFern.start(catalog, 1, Side::Back);
    CHECK(!noFern.place(catalog, 3, Side::Front, {1, -1}));
    CHECK(noFern.tiles().size() == 1);


    const auto front = board.place(catalog, 2, Side::Front, {2, 0});
    CHECK(front);
    CHECK(front.points == 2);
    CHECK(board.place(catalog, 4, Side::Back, {1, -1}));
    CHECK(board.tiles().at({0, 0}).covered.count() == 2);
    CHECK(board.tiles().at({2, 0}).covered.count() == 1);

    Board allDirections;
    allDirections.start(catalog, 1, Side::Back);
    for (std::size_t i = 0; i < corners.size(); ++i) {
        const auto placed = allDirections.place(catalog, 2, Side::Back, corners[i]);
        CHECK(placed);
        CHECK(placed.covered.size() == 1);
        CHECK(allDirections.tiles().at({0, 0}).covered.test(i));
    }
    CHECK(count(allDirections.visible(catalog), Symbol::Rain) == 5);

    Board blockedBySecondNeighbor;
    blockedBySecondNeighbor.start(catalog, 1, Side::Front);
    CHECK(blockedBySecondNeighbor.place(catalog, 2, Side::Back, {1, 1}));
    CHECK(blockedBySecondNeighbor.place(catalog, 2, Side::Back, {0, 2}));
    const auto blocked = blockedBySecondNeighbor.place(catalog, 2, Side::Back, {-1, 1});
    CHECK(!blocked);
    CHECK(blockedBySecondNeighbor.tiles().at({0, 2}).covered.none());

    const auto standard = baseCatalog();
    CHECK(standard.ids(Kind::Base).size() == 6);
    CHECK(standard.ids(Kind::Field).size() == 40);
    CHECK(standard.ids(Kind::Survey).size() == 40);
}

void scoringTests()
{
    const std::vector<PatternMatch> matches{
        {{{2, 0}, {3, 0}, {4, 0}}},
        {{{1, 0}, {2, 0}, {5, 0}}},
        {{{4, 0}, {6, 0}, {7, 0}}}
    };
    CHECK(maxDisjointMatches(matches) == 2);
    CHECK(maxDisjointMatches({}) == 0);
    CHECK(maxDisjointMatches({matches[0], matches[0]}) == 1);

    const auto catalog = exampleCatalog();
    Board board;
    board.start(catalog, 1, Side::Front);
    CHECK(board.place(catalog, 2, Side::Front, {-1, -1}));
    CHECK(board.place(catalog, 4, Side::Back, {1, 1}));

    Goal symbolic{"Signs", "One rain and one sketch", 3, {0, 1, 0, 0, 0, 1, 0}, {}};
    CHECK(scoreGoal(catalog, board, symbolic).points == 3);
    symbolic.required = {1, 0, 0, 0, 0, 0, 0};
    CHECK(scoreGoal(catalog, board, symbolic).points == 0);

    const HabitatPattern throughCamp{{
        {{0, 0}, Symbol::Wind}, {{-1, -1}, Symbol::Clay}, {{1, 1}, Symbol::Rain}
    }};
    Goal campGoal{"ThroughCamp", "Starter cards never count", 5, {}, {throughCamp}};
    CHECK(scoreGoal(catalog, board, campGoal).groups == 0);
    CHECK(scoreGoal(catalog, board, campGoal).points == 0);
    CHECK(board.place(catalog, 2, Side::Back, {2, 2}));
    const HabitatPattern nonCamp{{
        {{0, 0}, Symbol::Clay}, {{1, 1}, Symbol::Rain}, {{2, 2}, Symbol::Clay}
    }};
    Goal geometric{"Transect", "Three non-starter cards", 5, {}, {nonCamp}};
    CHECK(scoreGoal(catalog, board, geometric).groups == 0);
    const HabitatPattern validNonCamp{{
        {{-1, -1}, Symbol::Clay}, {{1, 1}, Symbol::Rain}, {{2, 2}, Symbol::Clay}
    }};
    Goal validGoal{"Valid", "Three non-starter cards", 5, {}, {validNonCamp}};
    CHECK(scoreGoal(catalog, board, validGoal).groups == 1);
    CHECK(scoreGoal(catalog, board, validGoal).points == 5);
    CHECK(baseGoals().size() == 16);
}
