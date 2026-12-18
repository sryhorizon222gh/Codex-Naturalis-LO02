#include "fixtures.hpp"

using namespace test;

TEST(cards, standard_distribution)
{
    auto cards = StandardCardFactory{}.createCatalog();
    CHECK(cards.size() == 86);
    const Kingdom kingdoms[]{Kingdom::Fungi, Kingdom::Plant, Kingdom::Animal, Kingdom::Insect};
    for (int id = 1; id <= 86; ++id) {
        const auto& card = cards.at(id);
        CHECK(card.id() == id);
        const auto& reverse = card.face(back);
        if (id > 80) {
            CHECK(card.category() == CardCategory::Starter && !card.kingdom());
            CHECK(!cards.findPlayable(id));
            CHECK(card.face(front).centerSymbols.size() == std::size_t((id - 81) / 2 + 1));
            CHECK(reverse.centerSymbols.empty());
            for (auto corner : reverse.corners) CHECK(corner.visible && corner.symbol);
            continue;
        }
        const auto k = kingdoms[((id - 1) % 40) / 10];
        CHECK(cards.findPlayable(id) == &card && card.kingdom() == k);
        CHECK(reverse.centerSymbols == std::vector<Symbol>{toSymbol(k)});
        for (auto corner : reverse.corners) CHECK(corner.isEmpty());
        CHECK(card.cost(back).empty() && !card.bonus(back));
        const int index = (id - 1) % 10;
        const auto* bonus = card.bonus(front);
        if (id <= 40) {
            CHECK(card.category() == CardCategory::Resource);
            CHECK((bonus ? bonus->printedPoints() : 0) == (index >= 7 ? 1 : 0));
        } else {
            CHECK(card.category() == CardCategory::Gold && bonus);
            if (index < 3) CHECK(dynamic_cast<const VisibleSymbolBonus*>(bonus));
            else if (index < 6) CHECK(dynamic_cast<const CoveredCornerBonus*>(bonus));
            else CHECK(dynamic_cast<const FlatBonus*>(bonus));
            CHECK(bonus->printedPoints() == (index < 3 ? 1 : index < 6 ? 2 : index < 9 ? 3 : 5));
            if (index == 9) CHECK(card.cost(front).count(toSymbol(k)) == 5);
        }
    }
    CHECK(cards.at(81).face(front).centerSymbols == std::vector<Symbol>{Symbol::Insect});
    CHECK(cards.at(85).face(front).corners[3].isHidden());
    CHECK(cards.at(1).face(front).corners[0].symbol == Symbol::Fungi);
    CHECK(cards.at(8).face(front).corners[2].isHidden());
    CHECK(cards.at(40).face(front).corners[1].symbol == Symbol::Insect);
    CHECK(cards.at(41).face(front).corners[2].symbol == Symbol::Quill);
    CHECK(cards.at(44).cost(front).count(Symbol::Fungi) == 3);
}

TEST(cards, invalid_entries)
{
    CardCatalog c;
    auto add = [&](int id, std::string name) {
        c.add(std::make_unique<StarterCard>(id, name, Face{}, Face{}));
    };
    add(1, "A");
    THROWS(std::invalid_argument, add(1, "B"));
    THROWS(std::invalid_argument, add(0, "B"));
    THROWS(std::invalid_argument, add(2, ""));
    CHECK(!c.findPlayable(2));
    THROWS(std::out_of_range, c.at(2));
}
