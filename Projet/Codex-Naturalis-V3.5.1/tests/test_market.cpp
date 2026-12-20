#include "fixtures.hpp"

using namespace test;
using D = DrawSource;

TEST(market, separate_rows)
{
    auto c = StandardCardFactory{}.createCatalog();
    Market m(c, {{11, 1, 2}, {61, 51, 41, 42}});
    CHECK(!m.draw(static_cast<D>(99)));
    CHECK(m.draw(D::ResourceA) == 2 && m.visible(D::ResourceA) == 11);
    CHECK(m.draw(D::ResourceA) == 11 && !m.visible(D::ResourceA));
    CHECK(!m.decksEmpty() && m.deckSize(CardCategory::Gold) == 2);
    CHECK(m.draw(D::GoldB) == 41 && m.visible(D::GoldB) == 51);
    auto top = m.topKingdom(c, CardCategory::Gold);
    CHECK(top && top == c.at(m.draw(D::GoldDeck).value()).kingdom());
    CHECK(m.decksEmpty() && m.canDrawAny());
    CHECK(m.draw(D::ResourceB) && m.draw(D::GoldA) && m.draw(D::GoldB));
    CHECK(!m.canDrawAny());
    THROWS(std::invalid_argument, Market(c, {{1, 1}, {}}));
    THROWS(std::invalid_argument, Market(c, {{41}, {1}}));
}
