#include "fixtures.hpp"

using namespace test;

TEST(board, bag_operations)
{
    ResourceBag a, b;
    a.add(Symbol::Quill, 2);
    a.add(Symbol::Animal);
    b.add(Symbol::Quill);
    CHECK(a.contains(b) && !b.contains(a) && a != b);
    CHECK(a.begin()->first == Symbol::Animal);
    CHECK(!a.remove(Symbol::Quill, 3) && a.count(Symbol::Quill) == 2);
    CHECK(a.remove(Symbol::Quill) && a.remove(Symbol::Animal) && a == b);
    CHECK(a.remove(Symbol::Quill) && a.empty());
}

TEST(board, restrictions_and_atomicity)
{
    auto c = StandardCardFactory{}.createCatalog();
    Board b;
    CHECK(!b.inspect(c, 1, back, {1, 1}));
    CHECK(!b.placeStarter(c, 1, back));
    CHECK(b.placeStarter(c, 85, front));
    CHECK(!b.placeStarter(c, 81, back));
    CHECK(!b.inspect(c, 1, back, {1, 0}));
    CHECK(!b.inspect(c, 1, back, {}));
    CHECK(!b.inspect(c, 1, back, {1, 1}));
    CHECK(!b.inspect(c, 81, back, {-1, -1}));
    CHECK(b.inspect(c, 1, back, {Board::kBoardLimit + 1, 1}).error.find("beyond") != std::string::npos);
    CHECK(b.place(c, 1, front, {-1, -1})); // New SE corner is hidden.
    CHECK(b.find({})->covered[0] && !b.inspect(c, 2, back, {-1, -1}));

    Board ring;
    CHECK(ring.placeStarter(c, 81, back));
    CHECK(ring.place(c, 2, back, {1, -1}));
    CHECK(ring.place(c, 2, front, {2, 0})); // SW closed, starter SE open.
    CHECK(ring.inspect(c, 3, back, {1, 1}).error == "A touching corner is hidden or covered.");
    auto before = ring;
    CHECK(!ring.place(c, 3, back, {1, 1}));
    CHECK(before.size() == ring.size() && before.visibleCounts(c) == ring.visibleCounts(c));
    for (const auto& t : before) {
        auto now = ring.find(t.coord);
        CHECK(now && now->covered == t.covered && now->cardId == t.cardId && now->side == t.side);
    }
}

TEST(board, projected_scoring)
{
    CardCatalog c;
    Face start, gold;
    start.corners[0].symbol = Symbol::Plant;
    start.corners[2].symbol = Symbol::Quill;
    gold.corners[1].symbol = Symbol::Quill;
    ResourceBag cost;
    cost.add(Symbol::Plant);
    c.add(std::make_unique<StarterCard>(1, "Start", start, Face{}));
    c.add(std::make_unique<GoldCard>(2, "Gold", Kingdom::Plant, gold, Face{}, cost,
                                    std::make_unique<VisibleSymbolBonus>(1, Symbol::Quill)));
    Board b;
    CHECK(b.placeStarter(c, 1, front));
    CHECK(b.inspect(c, 2, front, {1, 1}).points == 1);
    auto move = b.place(c, 2, front, {-1, -1});
    CHECK(move && move.points == 2 && !move.visibleAfter.contains(cost));
    CHECK(!b.inspect(c, 2, front, {1, 1}));
}

TEST(board, surrounded_spot)
{
    auto c = StandardCardFactory{}.createCatalog();
    c.add(std::make_unique<GoldCard>(100, "Gold", Kingdom::Animal, Face{}, Face{}, ResourceBag{},
                                    std::make_unique<CoveredCornerBonus>(2)));
    Board b;
    CHECK(b.placeStarter(c, 81, back));
    Coord path[]{{1,-1}, {2,0}, {3,1}, {2,2}, {1,3}, {0,2}};
    for (int n = 1; n <= 4; ++n) {
        if (n > 1) {
            CHECK(b.place(c, 1, back, path[2*n-4]));
            CHECK(b.place(c, 2, back, path[2*n-3]));
        }
        Board copy = b;
        auto move = copy.place(c, 100, front, {1,1});
        CHECK(move && move.covered.size() == std::size_t(n) && move.points == 2*n);
    }
    CHECK(std::distance(b.cbegin(), b.cend()) == 7);
    std::set<Coord> legal;
    for (const auto& tile : b) {
        CHECK(b.find(tile.coord) == &tile);
        for (auto d : kCornerOffsets) {
            Coord p{tile.coord.x + d.x, tile.coord.y + d.y};
            if (b.inspect(c, 100, front, p)) legal.insert(p);
        }
    }
    CHECK(b.legalPositions(c, 100, front) == std::vector<Coord>(legal.begin(), legal.end()));
    for (const auto& [pos, preview] : b.previews(c, 100, front)) {
        auto expected = b.inspect(c, 100, front, pos);
        CHECK(legal.erase(pos) && expected && expected.points == preview.points);
        CHECK(expected.covered == preview.covered && expected.visibleAfter == preview.visibleAfter);
    }
    CHECK(legal.empty());
}

TEST(board, batch_matches_individual_placements)
{
    const auto cards = StandardCardFactory{}.createCatalog();
    Board board;
    CHECK(board.placeStarter(cards, 81, back));
    std::mt19937 rng(34);
    bool multiple = false, paid = false;
    for (int turn = 0; turn < 18; ++turn) {
        std::set<Coord> candidates;
        for (const auto& tile : board)
            for (auto d : kCornerOffsets) candidates.insert({tile.coord.x+d.x, tile.coord.y+d.y});
        const PlacementBatch batch(board, cards);
        const auto sites = board.legalPositions(cards, 1, back);
        for (int id : {1, 15, 38, 47, 62, 64}) {
            for (auto side : {front, back}) {
                auto moves = batch.previews(id, side);
                std::size_t index = 0;
                for (auto pos : candidates) {
                    if (!board.inspect(cards, id, side, pos)) continue;
                    CHECK(index < moves.size() && moves[index].first == pos);
                    const auto& preview = moves[index++].second;
                    Board copy = board;
                    auto actual = copy.place(cards, id, side, pos);
                    CHECK(actual && actual.points == preview.points && actual.covered == preview.covered);
                    CHECK(copy.visibleCounts(cards) == preview.visibleAfter);
                    multiple |= actual.covered.size() >= 2;
                    paid |= id > 40 && side == front;
                }
                CHECK(index == moves.size());
                batch.simulate(id, side, [&](Coord, const PlacementPreview& p, const Board& next, int delta) {
                    CHECK(next.visibleCounts(cards) == p.visibleAfter);
                    CHECK(int(next.legalPositions(cards, 1, back).size()) - int(sites.size()) == delta);
                });
            }
        }
        CHECK(!sites.empty());
        CHECK(board.place(cards, 1 + 10 * (turn % 4), turn % 5 ? back : front, sites[rng() % sites.size()]));
    }
    CHECK(multiple && paid);
}

TEST(board, sparse_bag_order_and_removal)
{
    ResourceBag bag;
    std::map<Symbol, int> reference;
    std::mt19937 rng(42);
    for (int i = 0; i < 1000; ++i) {
        Symbol s = static_cast<Symbol>(rng() % 7);
        if (rng() % 2) {
            bag.add(s);
            ++reference[s];
        } else {
            CHECK(bag.remove(s) == (reference.count(s) > 0));
            if (reference.count(s) && !--reference[s]) reference.erase(s);
        }
        ResourceBag rebuilt;
        for (auto [key, count] : reference) rebuilt.add(key, count);
        CHECK(rebuilt == bag);
        auto it = bag.begin();
        for (auto [key, count] : reference) {
            CHECK(it != bag.end() && it->first == key && it->second == count);
            ++it;
        }
        CHECK(it == bag.end());
    }
}
