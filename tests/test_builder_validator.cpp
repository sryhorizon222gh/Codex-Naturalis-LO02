#include "fixtures.hpp"
#include "ai/controller.hpp"
#include "core/builder.hpp"
#include "core/validator.hpp"

using namespace codex;
using namespace codex::ai;
using namespace codex::expansions;

namespace {

class PassiveRival final : public RivalStrategy {
public:
    std::string name() const override { return "Passive"; }
    std::string difficultyLabel() const override { return "Test"; }
    void prepare(const CardCatalog&, DeckOrder& decks) override { decks.resource.pop_back(); }
    std::vector<RivalMove> takeTurn(const CardCatalog&, Market&, const ObjectiveCatalog&,
                                    const std::vector<ObjectiveId>&) override { return {}; }
    int score() const override { return 0; }
    int startingScore() const override { return 0; }
    const ResourceBag& resources() const override { return resources_; }
    const std::vector<CardId>& draftedCards() const override { return cards_; }
    bool winsTie(int, int) const override { return false; }
private:
    ResourceBag resources_;
    std::vector<CardId> cards_;
};

}  // namespace

TEST(builder_validator, construction)
{
    auto game = GameBuilder{}.withSeed(5).addPlayers(test::players(2)).withRules({})
        .withTargetScore(12).withDrawOnFinalRound(false).build();
    CHECK(game.playerCount() == 2 && !game.rival());
    CHECK(game.rules().triggerScore == 12);
    CHECK(!game.rules().drawOnFinalRound);
    CHECK(GameStateValidator::validate(game));
    auto solo = GameBuilder{}.addPlayer("One", PawnColor::Green)
        .withRivalDifficulty(RivalDifficulty::Hard).build();
    CHECK(dynamic_cast<const TyborAI*>(solo.rival()));
    CHECK(solo.rival()->startingScore() == 4);
    auto custom = GameBuilder{}.addPlayers(test::players(1)).withRival(std::make_unique<PassiveRival>()).build();
    CHECK(custom.rival()->name() == "Passive");
    CHECK(GameStateValidator::validate(custom));
    THROWS(std::invalid_argument, GameBuilder{}.build());
    THROWS(std::invalid_argument, GameBuilder{}.addPlayers(test::players(2)).withTargetScore(0).build());
    THROWS(std::invalid_argument, GameBuilder{}.addPlayers(test::players(2)).withFixedDeck({}).build());
}

TEST(builder_validator, catalogs_and_order)
{
    auto expanded = GameBuilder{}.addPlayers(test::players(2))
        .withCardFactory(makeCardFactory(ExpansionId::Chronicles))
        .withObjectiveFactory(makeObjectiveFactory(ExpansionId::Chronicles)).build();
    auto cards = StandardCardFactory{}.createCatalog();
    auto objectives = StandardObjectiveFactory{}.createCatalog();
    CHECK(expanded.catalog().size() > cards.size());
    CHECK(expanded.objectives().size() > objectives.size());
    auto decks = shuffledDeckOrder(cards, 88);
    Market expected(cards, decks);
    auto fixed = GameBuilder{}.addPlayers(test::players(2)).withFixedDeck(decks)
        .withCardFactory(makeCardFactory(ExpansionId::Chronicles))
        .withCatalogs(std::move(cards), std::move(objectives)).build();
    for (auto source : kAllDrawSources) CHECK(fixed.market().visible(source) == expected.visible(source));
}

TEST(builder_validator, all_phases)
{
    for (auto expansion : {ExpansionId::Standard, ExpansionId::Chronicles}) {
        for (int n = 1; n <= 4; ++n) {
            session::MatchSession match(test::players(n), 17, {{}, expansion});
            std::vector<std::unique_ptr<PlayerController>> bots;
            for (int i = 0; i < n; ++i) bots.push_back(makeAI(AIType::Greedy));
            CHECK(runAutomatedMatch(match, bots, 2000, true) > 0);
            CHECK(match.game().phase() == Phase::Finished);
        }
    }
}

TEST(builder_validator, partial_inventory)
{
    auto decks = shuffledDeckOrder(StandardCardFactory{}.createCatalog(), 12);
    decks.resource.resize(7);
    decks.gold.resize(5);
    auto game = GameBuilder{}.addPlayers(test::players(2)).withFixedDeck(decks).build();
    CHECK(GameStateValidator::validate(game));
    test::setup(game);
    while (game.phase() != Phase::Finished) {
        test::advance(game);
        CHECK(GameStateValidator::validate(game));
    }
}

TEST(builder_validator, wrong_winner)
{
    Game game(test::players(2), 7);
    test::setup(game);
    while (game.phase() != Phase::Finished) test::advance(game);
    auto& result = const_cast<GameResult&>(*game.result());
    result.winners = {1 - result.winners.front()};
    CHECK(!GameStateValidator::validate(game));
}

TEST(builder_validator, coverage_and_connectivity)
{
    Game game(test::players(2), 7);
    test::setup(game);
    const auto& board = game.activePlayer().board();
    test::playCard(game);
    auto& origin = const_cast<PlacedCard&>(*board.find({}));
    origin.covered.reset();
    CHECK(!GameStateValidator::validate(game));

    // A pair of neighboring cards detached from the starter.
    auto& tiles = const_cast<std::map<Coord, PlacedCard>&>(board.tiles());
    auto tile = *std::find_if(board.begin(), board.end(), [](auto& t) { return t.coord != Coord{}; });
    tiles.erase(tile.coord);
    tile.coord = {4, 4};
    tile.covered.set(2);
    tiles.emplace(tile.coord, tile);
    auto& p = const_cast<Player&>(game.activePlayer());
    const auto id = p.hand().front();
    CHECK(p.removeFromHand(id));
    tiles.emplace(Coord{5, 5}, PlacedCard{{5, 5}, id, test::back, {}});
    auto& events = const_cast<std::vector<GameEvent>&>(game.events());
    for (auto& event : events)
        if (auto* placed = std::get_if<CardPlaced>(&event)) placed->where = tile.coord;
    events.emplace_back(CardPlaced{game.actor(), id, test::back, {5, 5}});
    const auto report = GameStateValidator::validate(game);
    CHECK(std::any_of(report.errors.begin(), report.errors.end(), [](const auto& e) {
        return e.find("Disconnected") != std::string::npos;
    }));
}

TEST(builder_validator, premature_objective)
{
    Game game(test::players(2), 7);
    CHECK(game.chooseStarterSide(0, test::back) && game.chooseStarterSide(1, test::back));
    auto& next = const_cast<Player&>(game.playerAt(1));
    next.setSecretObjective(next.offeredObjectives().front());
    CHECK(!GameStateValidator::validate(game));
}

TEST(builder_validator, duplicate_in_deck)
{
    auto decks = shuffledDeckOrder(StandardCardFactory{}.createCatalog(), 7);
    auto game = GameBuilder{}.addPlayers(test::players(2)).withFixedDeck(decks).build();
    test::setup(game);
    auto& p = const_cast<Player&>(game.activePlayer());
    CHECK(p.removeFromHand(p.hand().front()));
    p.addToHand(decks.resource.front());
    CHECK(!GameStateValidator::validate(game));
}

TEST(builder_validator, premature_hand)
{
    Game g(test::players(2), 1);
    CHECK(g.chooseStarterSide(0, test::back));
    auto card = const_cast<Market&>(g.market()).draw(DrawSource::ResourceDeck);
    const_cast<Player&>(g.playerAt(0)).addToHand(card.value());
    CHECK(!GameStateValidator::validate(g));
}

TEST(builder_validator, unearned_points)
{
    Game g(test::players(2), 7);
    test::setup(g);
    const_cast<Player&>(g.activePlayer()).addPoints(100);
    CHECK(!GameStateValidator::validate(g));
}

TEST(builder_validator, missing_events)
{
    Game g(test::players(2), 7);
    test::setup(g);
    auto& events = const_cast<std::vector<GameEvent>&>(g.events());
    events.clear();
    CHECK(!GameStateValidator::validate(g));
}

TEST(builder_validator, inconsistent_turn_and_finish)
{
    Game g(test::players(2), 7);
    test::setup(g);
    auto& events = const_cast<std::vector<GameEvent>&>(g.events());
    auto& turn = std::get<TurnChanged>(events.back());
    ++turn.round;
    CHECK(!GameStateValidator::validate(g));
    --turn.round;
    test::finish(g);
    std::get<GameFinished>(events.back()).winners.clear();
    CHECK(!GameStateValidator::validate(g));
}
