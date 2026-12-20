#include "fixtures.hpp"
#include "expansions/expansion.hpp"

using namespace test;
using namespace codex::expansions;

TEST(expansions, catalogs)
{
    CHECK(expansionFrom(" \tStAndard\r") == ExpansionId::Standard);
    CHECK(expansionFrom("\vCHRONICLES\n\f") == ExpansionId::Chronicles);
    CHECK(!expansionFrom("  ") && !expansionFrom("Forest Chronicles"));
    CHECK(std::string(displayName(ExpansionId::Standard)) == "Standard");
    CHECK(std::string(displayName(ExpansionId::Chronicles)) == "Forest Chronicles");
    CHECK(std::string(toString(ExpansionId::Chronicles)) == "chronicles");
    THROWS(std::invalid_argument, ChroniclesCardFactory(nullptr));
    THROWS(std::invalid_argument, ChroniclesObjectiveFactory(nullptr));
    CHECK(StandardCardFactory{}.createCatalog().size() == 86);
    CHECK(StandardObjectiveFactory{}.createCatalog().size() == 16);
    auto cards = makeCardFactory(ExpansionId::Chronicles)->createCatalog();
    auto objectives = makeObjectiveFactory(ExpansionId::Chronicles)->createCatalog();
    CHECK(cards.size() == 94 && objectives.size() == 20);
    CHECK(catalogFingerprintHex(cards, objectives) == "701d55c59c7273f2");
    CHECK(cards.ids(CardCategory::Starter).size() == 6);
    CHECK(cards.ids(CardCategory::Resource).size() == 44);
    CHECK(cards.ids(CardCategory::Gold).size() == 44);
    for (int id = 201; id <= 208; ++id) {
        const auto& card = cards.at(id);
        CHECK(card.face(back).centerSymbols == std::vector<Symbol>{toSymbol(*card.kingdom())});
        for (auto corner : card.face(back).corners) CHECK(corner.isEmpty());
        CHECK(objectives.at(301 + (id - 201) % 4).matchesCardHint(*cards.findPlayable(id)));
    }
    for (int n : {1, 2}) {
        auto game = createGame(ExpansionId::Chronicles, players(n), 7);
        CHECK((game.rival() != nullptr) == (n == 1));
        setup(game);
        finish(game);
    }
}

TEST(expansions, sets)
{
    using S = Symbol;
    THROWS(std::invalid_argument, SymbolSetBonus(-1, "x", {S::Plant}));
    THROWS(std::invalid_argument, SymbolSetBonus(1, "", {S::Plant}));
    THROWS(std::invalid_argument, SymbolSetBonus(1, "x", {}));
    SymbolSetBonus bonus(3, "pair", {S::Plant, S::Plant});
    ResourceBag bag;
    CHECK(!bonus.evaluate({}) && !bonus.evaluate({0, &bag}));
    bag.add(S::Plant, 5);
    CHECK(bonus.clone()->evaluate({0, &bag}) == 6);
    CHECK(bonus.printedPoints() == 3 && bonus.describe() == "3 per pair");
    CHECK(bonus.badge() == "3S" && bonus.clone()->badge() == "3S");

    auto cards = makeCardFactory(ExpansionId::Chronicles)->createCatalog();
    Face rich{{}, {S::Plant, S::Plant, S::Animal, S::Animal, S::Insect, S::Insect,
                   S::Fungi, S::Quill, S::Inkwell, S::Manuscript}};
    cards.add(std::make_unique<StarterCard>(500, "Rich", rich, rich));
    for (int id = 205; id <= 208; ++id) {
        Board board;
        CHECK(board.placeStarter(cards, 500, front));
        auto placed = board.place(cards, id, front, {1, 1});
        CHECK(placed && placed.points == (id == 207 ? 2 : id == 208 ? 3 : id - 204));
    }
}

TEST(expansions, diamonds)
{
    auto cards = makeCardFactory(ExpansionId::Chronicles)->createCatalog();
    DiamondObjective diamond(301, Kingdom::Plant);
    CHECK(diamond.matchesCardHint(*cards.findPlayable(201)));
    CHECK(!diamond.matchesCardHint(*cards.findPlayable(202)));
    Board board;
    CHECK(board.placeStarter(cards, 81, back));
    int id = 500;
    auto add = [&](Board& b, Coord pos, Kingdom kingdom = Kingdom::Plant) {
        ++id;
        cards.add(std::make_unique<ResourceCard>(id, "Tile", kingdom, Face{}, Face{}));
        CHECK(b.place(cards, id, back, pos));
    };
    add(board, {1, 1});
    add(board, {2, 0});
    add(board, {3, 1});
    CHECK(!diamond.score(board, cards));
    auto wrong = board;
    add(wrong, {2, 2}, Kingdom::Animal);
    CHECK(!diamond.score(wrong, cards));
    add(board, {2, 2});
    CHECK(diamond.score(board, cards) == 4);
    auto overlap = board;
    add(overlap, {4, 0});
    add(overlap, {5, 1});
    add(overlap, {4, 2});
    CHECK(diamond.countMatches(overlap, cards) == 1);
    add(board, {4, 2});
    add(board, {5, 1});
    add(board, {6, 2});
    add(board, {5, 3});
    CHECK(diamond.countMatches(board, cards) == 2 && diamond.score(board, cards) == 8);
}

TEST(expansions, registry_and_chaining)
{
    auto registry = ExpansionRegistry::createDefault();
    CHECK(registry.contains("standard") && registry.contains("chronicles"));
    CHECK(registry.ids().size() == 2);
    THROWS(std::invalid_argument, registry.registerExpansion({" ", "Missing", {}, {}}));
    THROWS(std::invalid_argument, registry.registerExpansion({"extra", "", {}, {}}));
    THROWS(std::invalid_argument, registry.registerExpansion({" STANDARD ", "Duplicate", {}, {}}));
    THROWS(std::invalid_argument, registry.buildCardFactory({"missing"}));
    THROWS(std::invalid_argument, registry.buildObjectiveFactory({"missing"}));

    struct ExtraCards final : CardFactoryDecorator {
        using CardFactoryDecorator::CardFactoryDecorator;
        CardCatalog createCatalog() const override
        {
            auto cards = inner().createCatalog();
            CHECK(cards.size() == 94);
            cards.add(std::make_unique<ResourceCard>(209, "Extra", Kingdom::Plant, Face{}, Face{{}, {Symbol::Plant}}));
            return cards;
        }
    };
    struct ExtraObjectives final : ObjectiveFactoryDecorator {
        using ObjectiveFactoryDecorator::ObjectiveFactoryDecorator;
        ObjectiveCatalog createCatalog() const override
        {
            auto objectives = inner().createCatalog();
            CHECK(objectives.size() == 20);
            objectives.add(std::make_unique<DiamondObjective>(305, Kingdom::Plant));
            return objectives;
        }
    };
    registry.registerExpansion({" Extra ", " Extra ",
        [](auto base) { return std::make_unique<ExtraCards>(std::move(base)); },
        [](auto base) { return std::make_unique<ExtraObjectives>(std::move(base)); }});
    CHECK(registry.at("extra").name == "Extra");
    CHECK(registry.buildCardFactory({"chronicles", "extra"})->createCatalog().size() == 95);
    CHECK(registry.buildObjectiveFactory({"chronicles", "extra"})->createCatalog().size() == 21);
}
