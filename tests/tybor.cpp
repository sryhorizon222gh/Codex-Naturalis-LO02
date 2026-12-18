#include "core/game.hpp"
#include "console/console.hpp"
#include "test.hpp"

#include <algorithm>
#include <set>
#include <sstream>

using namespace canopy;

namespace {

void baseCards()
{
    const auto catalog = baseCatalog();
    CHECK(catalog.ids(Kind::Base).size() == 6);
    CHECK(catalog.ids(Kind::Field).size() == 40);
    CHECK(catalog.ids(Kind::Survey).size() == 40);
    CHECK(baseGoals().size() == 16);
    std::set<std::string> names;
    for (auto kind : {Kind::Field, Kind::Survey}) {
        std::array<int, 4> perHabitat{};
        for (auto id : catalog.ids(kind)) {
            const auto& card = catalog.at(id);
            CHECK(names.insert(card.name).second);
            ++perHabitat.at(static_cast<std::size_t>(card.habitat));
            const auto& back = card.face(Side::Back);
            CHECK(back.center == card.habitat && !back.points);
            for (auto s : back.ports) CHECK(s == Symbol::Blank);
        }
        for (int count : perHabitat) CHECK(count == 10);
    }
    Board board;
    board.start(catalog, 83, Side::Back);
    for (int i = 1; i <= 4; ++i) {
        CHECK(board.place(catalog, i, Side::Back, {i, i}));
    }
    bool checked = false;
    for (auto id : catalog.ids(Kind::Survey)) {
        if (catalog.at(id).face(Side::Front).bonus != Bonus::Corners) continue;
        for (const auto& preview : board.previews(catalog, id, Side::Front)) {
            CHECK(preview.second.points == 2 * static_cast<int>(preview.second.covered.size()));
            checked = true;
        }
    }
    CHECK(checked);
    CHECK(scoreGoal(catalog, board, baseGoals().at(8)).points >= 2);
}

void decisions()
{
    const auto catalog = baseCatalog();
    const CardId plant = 11;
    const CardId plant2 = 12;
    const CardId plantGold = 57;   // 3 Plant -> 3 pts
    const CardId plantGold2 = 58;  // 3 Plant -> 3 pts
    const CardId five = 60;        // 5 Plant -> 5 pts
    const CardId fungiQuill = 41;  // 2 Fungi + 1 Animal -> 1 pt per Quill
    CHECK(catalog.at(five).face(Side::Front).points == 5);
    const PublicGoals unrelated{8, 10};  // Fungi 3, Animal 3
    Rival rival;
    rival.habitatVisits[0] = 2;  // 2 Plant
    Market market(catalog, {{plant2, plant}, {plantGold2, plantGold}});
    auto left = takeColumn(catalog, market, rival, unrelated, false);
    CHECK(left && left->decision == Decision::Field && left->card == plant);
    auto right = takeColumn(catalog, market, rival, unrelated, true);
    CHECK(right && right->decision == Decision::Score && right->points == 3);
    CHECK(rival.points == 3 && rival.drafted.size() == 1);
    CHECK(rival.habitatVisits[0] == 3);
    CHECK(market.visible(Source::FieldB) == plant2);

    auto pick = [&](CardId id, const PublicGoals& goals, bool hasField) {
        Rival r;
        DeckOrder decks{{}, {id}};
        if (hasField) decks.field.push_back(plant);
        Market m(catalog, decks);
        const auto move = takeColumn(catalog, m, r, goals, false);
        CHECK(move && move->points == 0 && r.drafted.size() == 1);
        return move->decision;
    };
    CHECK(pick(five, {9, 8}, true) == Decision::Five);
    CHECK(pick(plantGold, {9, 8}, true) == Decision::Objective);
    CHECK(pick(fungiQuill, {15, 10}, true) == Decision::Objective);
    CHECK(pick(plantGold, unrelated, true) == Decision::Field);
    CHECK(pick(plantGold, unrelated, false) == Decision::Fallback);
    Market onlyField(catalog, {{plant}, {}});
    CHECK(takeColumn(catalog, onlyField, rival, unrelated, false));
    CHECK(!takeColumn(catalog, onlyField, rival, unrelated, false));
    CHECK(tyborWinner(20, 20) == 1 && tyborWinner(21, 20) == 0 && tyborWinner(19, 20) == 1);
}

// No visible symbols or mixed patterns, no affordable surveys, empty reserves.
void tiedGame()
{
    using S = Symbol;
    const Face blank{{S::Blank, S::Blank, S::Blank, S::Blank}};
    Face expensive = blank;
    expensive.cost = {10, 10, 10, 10};
    std::vector<Card> cards{{1, "Camp", Kind::Base, S::Fern, {blank, blank}}};
    DeckOrder decks;
    for (int i = 0; i < 8; ++i) {
        cards.push_back({i + 2, "Field", Kind::Field, static_cast<S>(i % 4), {blank, blank}});
        decks.field.push_back(i + 2);
    }
    for (int i = 10; i <= 12; ++i) {
        cards.push_back({i, "Survey", Kind::Survey, S::Fern, {expensive, blank}});
        decks.survey.push_back(i);
    }
    Game game(Catalog(std::move(cards)), {"Player"}, decks, 7, RuleConfig::foundation(Opponent::Standard));
    CHECK(game.setup(0, Side::Back, 0));
    for (int i = 1; i <= 2; ++i) {
        CHECK(game.place(0, game.activePlayer().hand.front(), Side::Back, {i, i}));
        if (game.phase() == Phase::Draw) {
            for (auto source : drawSources) {
                if (game.market().canDraw(source)) {
                    CHECK(game.draw(0, source));
                    break;
                }
            }
        }
        CHECK(game.playRival());
    }
    CHECK(game.phase() == Phase::Finished);
    CHECK(game.result()->rows[0].total() == 0 && game.result()->rows[1].total() == 0);
    CHECK(game.result()->winners == std::vector<std::size_t>{1});
}

void fullGame(Opponent difficulty, unsigned seed)
{
    const auto rules = RuleConfig::foundation(difficulty);
    Game game({"Player"}, seed, rules);
    CHECK(game.rival() && game.actor() == 0);
    const auto& rival = *game.rival();
    const auto n = difficulty == Opponent::Easy ? 2U : 4U;
    CHECK(rival.drafted.size() == n);
    CHECK(std::count(rival.habitatVisits.begin(), rival.habitatVisits.end(), 1) == static_cast<int>(n));
    CHECK(rival.points == (difficulty == Opponent::Hard ? 4 : 0));
    CHECK(game.market().deckSize(Kind::Field) == 36 - n);
    CHECK(game.market().deckSize(Kind::Survey) == 37);
    CHECK(game.setup(0, Side::Back, 0));
    std::ostringstream commands;
    commands << (difficulty == Opponent::Easy ? "easy" : difficulty == Opponent::Hard ? "hard" : "tybor")
             << "\nPlayer\nb\n1\n";
    int rounds = 0;
    while (game.phase() != Phase::Finished) {
        CHECK(++rounds < 40);
        const auto& player = game.activePlayer();
        const auto id = player.hand.front();
        const auto where = player.board.legalPositions(game.catalog(), id, Side::Back).at(0);
        commands << "p 1 b " << where.x << ' ' << where.y << '\n';
        CHECK(game.place(0, id, Side::Back, where));
        if (game.phase() == Phase::Draw) {
            for (std::size_t i = 0; i < drawSources.size(); ++i) {
                if (game.market().canDraw(drawSources[i])) {
                    commands << i+1 << '\n';
                    CHECK(game.draw(0, drawSources[i]));
                    break;
                }
            }
        }
        CHECK(game.phase() == Phase::Rival);
        const auto before = rival.points;
        const auto action = game.playRival();
        CHECK(action && rival.points == before + action.points);
    }
    const auto& result = *game.result();
    CHECK(result.rows[1].goals.empty());
    CHECK(result.rows[1].total() == rival.points);
    CHECK(result.winners.size() == 1);
    CHECK(result.winners.front() == (result.rows[0].total() > rival.points ? 0U : 1U));
    if (seed == 0) {
        std::istringstream input(commands.str() + "q\n");
        std::ostringstream output;
        CHECK(runConsole(input, output, seed) == 0);
        CHECK(output.str().find("Tybor took") != std::string::npos);
        CHECK(output.str().find("Tybor | total " + std::to_string(rival.points)) != std::string::npos);
        CHECK(output.str().find("Winner | " + result.rows[result.winners.front()].name) != std::string::npos);
    }
}

} // namespace

void tyborTests()
{
    baseCards();
    decisions();
    tiedGame();
    for (auto level : {Opponent::Easy, Opponent::Standard, Opponent::Hard}) {
        for (unsigned seed = 0; seed < 50; ++seed) fullGame(level, seed);
    }
}
