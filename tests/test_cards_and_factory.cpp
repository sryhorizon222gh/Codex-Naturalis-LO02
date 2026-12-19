#include "fixtures.hpp"
#include "session/session.hpp"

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

TEST(cards, full_standard_catalog_regression)
{
    // NW NE SE SW. Symbols 0..6, empty 7, hidden 8. Effects 8 flat, 9 covered.
    constexpr struct {
        int id, kingdom;
        const char *face, *reverse, *center, *cost;
        int points, effect;
    } expected[] = {
        {1,2,"2782","7777","","0000",0,8},
        {2,2,"2278","7777","","0000",0,8},
        {3,2,"7822","7777","","0000",0,8},
        {4,2,"8227","7777","","0000",0,8},
        {5,2,"8420","7777","","0000",0,8},
        {6,2,"5218","7777","","0000",0,8},
        {7,2,"2376","7777","","0000",0,8},
        {8,2,"7287","7777","","0000",1,8},
        {9,2,"2877","7777","","0000",1,8},
        {10,2,"8772","7777","","0000",1,8},
        {11,0,"0780","7777","","0000",0,8},
        {12,0,"0078","7777","","0000",0,8},
        {13,0,"7800","7777","","0000",0,8},
        {14,0,"8007","7777","","0000",0,8},
        {15,0,"8304","7777","","0000",0,8},
        {16,0,"2058","7777","","0000",0,8},
        {17,0,"6810","7777","","0000",0,8},
        {18,0,"7780","7777","","0000",1,8},
        {19,0,"7708","7777","","0000",1,8},
        {20,0,"8077","7777","","0000",1,8},
        {21,1,"1187","7777","","0000",0,8},
        {22,1,"8711","7777","","0000",0,8},
        {23,1,"1871","7777","","0000",0,8},
        {24,1,"7118","7777","","0000",0,8},
        {25,1,"8315","7777","","0000",0,8},
        {26,1,"0168","7777","","0000",0,8},
        {27,1,"4821","7777","","0000",0,8},
        {28,1,"8771","7777","","0000",1,8},
        {29,1,"7817","7777","","0000",1,8},
        {30,1,"7187","7777","","0000",1,8},
        {31,3,"3387","7777","","0000",0,8},
        {32,3,"8733","7777","","0000",0,8},
        {33,3,"3873","7777","","0000",0,8},
        {34,3,"7338","7777","","0000",0,8},
        {35,3,"8431","7777","","0000",0,8},
        {36,3,"6328","7777","","0000",0,8},
        {37,3,"3085","7777","","0000",0,8},
        {38,3,"3787","7777","","0000",1,8},
        {39,3,"7738","7777","","0000",1,8},
        {40,3,"8377","7777","","0000",1,8},
        {41,2,"8747","7777","","0120",1,4},
        {42,2,"7578","7777","","1020",1,5},
        {43,2,"6787","7777","","0021",1,6},
        {44,2,"7778","7777","","0130",2,9},
        {45,2,"7787","7777","","1030",2,9},
        {46,2,"7877","7777","","0031",2,9},
        {47,2,"5788","7777","","0030",3,8},
        {48,2,"4788","7777","","0030",3,8},
        {49,2,"8678","7777","","0030",3,8},
        {50,2,"7887","7777","","0050",5,8},
        {51,0,"4787","7777","","2001",1,4},
        {52,0,"7678","7777","","2010",1,6},
        {53,0,"7875","7777","","2100",1,5},
        {54,0,"8777","7777","","3001",2,9},
        {55,0,"7787","7777","","3100",2,9},
        {56,0,"7877","7777","","3010",2,9},
        {57,0,"7884","7777","","3000",3,8},
        {58,0,"6788","7777","","3000",3,8},
        {59,0,"8578","7777","","3000",3,8},
        {60,0,"7788","7777","","5000",5,8},
        {61,1,"5787","7777","","0201",1,5},
        {62,1,"7768","7777","","1200",1,6},
        {63,1,"7874","7777","","0210",1,4},
        {64,1,"7778","7777","","0301",2,9},
        {65,1,"7877","7777","","0310",2,9},
        {66,1,"8777","7777","","1300",2,9},
        {67,1,"7886","7777","","0300",3,8},
        {68,1,"7588","7777","","0300",3,8},
        {69,1,"8748","7777","","0300",3,8},
        {70,1,"8778","7777","","0500",5,8},
        {71,3,"7478","7777","","1002",1,4},
        {72,3,"7876","7777","","0102",1,6},
        {73,3,"8757","7777","","0012",1,5},
        {74,3,"7778","7777","","0103",2,9},
        {75,3,"7787","7777","","1003",2,9},
        {76,3,"7877","7777","","0013",2,9},
        {77,3,"5887","7777","","0003",3,8},
        {78,3,"7688","7777","","0003",3,8},
        {79,3,"8874","7777","","0003",3,8},
        {80,3,"7788","7777","","0005",5,8},
        {81,0,"7073","2013","3","0000",0,8},
        {82,0,"1727","0132","2","0000",0,8},
        {83,0,"7777","3102","02","0000",0,8},
        {84,0,"7777","0321","13","0000",0,8},
        {85,0,"7788","3210","130","0000",0,8},
        {86,0,"7788","2130","012","0000",0,8},
    };
    static_assert(std::size(expected) == 86);
    const auto cards = StandardCardFactory{}.createCatalog();
    ResourceBag visible;
    for (int i = 0; i < 7; ++i) visible.add(static_cast<Symbol>(i), i + 1);
    const PlacementContext ctx{2, &visible};
    int next = 1;
    for (const auto& row : expected) {
        CHECK(row.id == next++);
        const auto& card = cards.at(row.id);
        CHECK(card.id() == row.id);
        CHECK(card.category() == (row.id <= 40 ? CardCategory::Resource :
                                 row.id <= 80 ? CardCategory::Gold : CardCategory::Starter));
        if (row.id <= 80) CHECK(card.kingdom() == static_cast<Kingdom>(row.kingdom));
        else CHECK(!card.kingdom());
        for (auto side : {front, back}) {
            const auto& face = card.face(side);
            const auto digits = side == front ? row.face : row.reverse;
            for (int i = 0; i < 4; ++i) {
                const auto& corner = face.corners[i];
                CHECK(corner.visible == (digits[i] != '8'));
                if (digits[i] <= '6') CHECK(corner.symbol == static_cast<Symbol>(digits[i] - '0'));
                else CHECK(!corner.symbol);
            }
            std::vector<Symbol> centers;
            if (side == front) {
                for (char c : std::string(row.center)) centers.push_back(static_cast<Symbol>(c - '0'));
            } else if (row.id <= 80) centers.push_back(static_cast<Symbol>(row.kingdom));
            CHECK(face.centerSymbols == centers);
        }
        ResourceBag cost;
        for (int i = 0; i < 4; ++i) cost.add(static_cast<Symbol>(i), row.cost[i] - '0');
        CHECK(card.cost(front) == cost && card.cost(back).empty());
        CHECK(!card.bonus(back));
        const auto* bonus = card.bonus(front);
        if (!row.points) {
            CHECK(!bonus);
            continue;
        }
        CHECK(bonus && bonus->printedPoints() == row.points);
        int multiplier = 1;
        if (row.effect == 8) {
            CHECK(dynamic_cast<const FlatBonus*>(bonus));
        } else if (row.effect == 9) {
            CHECK(dynamic_cast<const CoveredCornerBonus*>(bonus));
            multiplier = 2;
        } else {
            CHECK(dynamic_cast<const VisibleSymbolBonus*>(bonus));
            multiplier = row.effect + 1;
        }
        CHECK(bonus->evaluate(ctx) == row.points * multiplier);
    }

    const auto& insect = cards.at(38).face(front).corners;
    CHECK(insect[0].visible && insect[0].symbol == Symbol::Insect && insect[1].isEmpty());
    CHECK(insect[2].isHidden() && insect[3].isEmpty());
    const auto& fungi = cards.at(47).face(front).corners;
    CHECK(fungi[0].visible && fungi[0].symbol == Symbol::Inkwell && fungi[1].isEmpty());
    CHECK(fungi[2].isHidden() && fungi[3].isHidden());
    const auto& animal = cards.at(62).face(front).corners;
    CHECK(animal[0].isEmpty() && animal[1].isEmpty());
    CHECK(animal[2].visible && animal[2].symbol == Symbol::Manuscript && animal[3].isHidden());

    using K = Kingdom;
    const struct {
        const char* name;
        int points;
        Objective::Pattern pattern;
    } goals[] = {
        {"Fungi diagonal", 2, {{{-1,1},K::Fungi}, {{0,0},K::Fungi}, {{1,-1},K::Fungi}}},
        {"Plant diagonal", 2, {{{-1,-1},K::Plant}, {{0,0},K::Plant}, {{1,1},K::Plant}}},
        {"Animal diagonal", 2, {{{-1,1},K::Animal}, {{0,0},K::Animal}, {{1,-1},K::Animal}}},
        {"Insect diagonal", 2, {{{-1,-1},K::Insect}, {{0,0},K::Insect}, {{1,1},K::Insect}}},
        {"Fungi L + Plant", 3, {{{0,-2},K::Fungi}, {{0,0},K::Fungi}, {{1,1},K::Plant}}},
        {"Plant L + Insect", 3, {{{0,-2},K::Plant}, {{0,0},K::Plant}, {{-1,1},K::Insect}}},
        {"Animal L + Fungi", 3, {{{0,2},K::Animal}, {{0,0},K::Animal}, {{1,-1},K::Fungi}}},
        {"Insect L + Animal", 3, {{{0,2},K::Insect}, {{0,0},K::Insect}, {{-1,-1},K::Animal}}},
        {"3 Fungi", 2, {}}, {"3 Plant", 2, {}}, {"3 Animal", 2, {}}, {"3 Insect", 2, {}},
        {"Three Objects", 3, {}}, {"2 Manuscript", 2, {}}, {"2 Inkwell", 2, {}}, {"2 Quill", 2, {}}
    };
    const auto objectives = StandardObjectiveFactory{}.createCatalog();
    CHECK(objectives.size() == 16);
    int id = 87;
    for (const auto& goal : goals) {
        const auto& actual = objectives.at(id);
        CHECK(actual.id() == id && actual.name() == goal.name);
        CHECK(actual.pointsPerMatch() == goal.points && actual.pattern() == goal.pattern);
        ++id;
    }

    const auto hex = catalogFingerprintHex(cards, objectives);
    CHECK(hex.size() == 16 && hex.find_first_not_of("0123456789abcdef") == hex.npos);
    CHECK(hex == catalogFingerprintHex(cards, objectives));
    CHECK(hex == "77a6167250ad6746");
    session::MatchConfig config;
    config.expansion = expansions::ExpansionId::Chronicles;
    session::MatchSession chronicles({{"P", PawnColor::Red}}, 7, config);
    CHECK(hex != chronicles.toRecord().catalogFingerprint);
    auto fingerprint = [&](Face face) {
        CardCatalog single;
        single.add(std::make_unique<StarterCard>(81, "Starter", face, Face{}));
        return catalogFingerprintHex(single, objectives);
    };
    Face face;
    const auto before = fingerprint(face);
    face.corners[0].visible = false;
    CHECK(before != fingerprint(face));
}
