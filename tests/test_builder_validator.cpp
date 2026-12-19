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
