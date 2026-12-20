#include "fixtures.hpp"

#include <cstdlib>

using namespace test;

namespace {
const auto cards = StandardCardFactory{}.createCatalog();
const auto goals = StandardObjectiveFactory{}.createCatalog();

Board start()
{
    Board b;
    CHECK(b.placeStarter(cards, 81, back));
    return b;
}

void diagonal(int id, int card, int dy)
{
    const auto& goal = goals.at(id);
    CHECK(goal.matchesCardHint(*cards.findPlayable(card)));
    CHECK(!goal.matchesCardHint(*cards.findPlayable(card == 1 ? 11 : 1)));
    Board line = start(), mirror = start(), gap = start();
    for (int i = 1; i <= 6; ++i) {
        CHECK(line.place(cards, card, back, {i, i*dy}));
        CHECK(goal.countMatches(line, cards) == i/3);
        CHECK(goal.score(line, cards) == 2*(i/3));
        CHECK(mirror.place(cards, card, back, {i, -i*dy}));
    }
    CHECK(goal.score(mirror, cards) == 0);
    for (int i : {-1, -2, 1, 2}) CHECK(gap.place(cards, card, back, {i, i*dy}));
    CHECK(goal.score(gap, cards) == 0);
    Board separated = start();
    const int filler = card == 1 ? 11 : 1;
    CHECK(separated.place(cards, card, back, {1,dy}));
    CHECK(separated.place(cards, card, back, {2,2*dy}));
    // Bridge around the missing third tile with a different kingdom.
    for (Coord p : {Coord{3,dy}, {4,2*dy}, {5,3*dy}})
        CHECK(separated.place(cards, filler, back, p));
    CHECK(separated.place(cards, card, back, {4,4*dy}));
    CHECK(goal.score(separated, cards) == 0);
}

void shape(int id, int primary, int secondary, int x, int y)
{
    const auto& goal = goals.at(id);
    CHECK(goal.matchesCardHint(*cards.findPlayable(primary)));
    CHECK(!goal.matchesCardHint(*cards.findPlayable(secondary)));
    auto pair = start();
    CHECK(pair.place(cards, primary, back, {1,-y}));
    CHECK(pair.place(cards, primary, back, {1,y}));
    Board wrong = pair, mirror = pair;
    CHECK(wrong.place(cards, primary, back, {1+x,2*y}));
    CHECK(mirror.place(cards, secondary, back, {1-x,2*y}));
    CHECK(goal.score(wrong, cards) == 0 && goal.score(mirror, cards) == 0);
    CHECK(pair.place(cards, secondary, back, {1+x,2*y}));
    CHECK(goal.score(pair, cards) == 3);
    CHECK(pair.place(cards, primary, back, {1,3*y}));
    CHECK(pair.place(cards, secondary, back, {1+x,4*y}));
    CHECK(goal.countMatches(pair, cards) == 1);
    Board excluded = start();
    CHECK(excluded.place(cards, secondary, back, {x,y}));
    CHECK(excluded.place(cards, secondary, back, {-x,-y}));
    CHECK(excluded.place(cards, primary, back, {0,-2*y}));
    CHECK(goal.score(excluded, cards) == 0);
}

void symbols(int id, Symbol s, int group, int hint)
{
    const auto& goal = goals.at(id);
    CHECK(goal.matchesCardHint(*cards.findPlayable(hint)));
    CHECK(!goal.matchesCardHint(*cards.findPlayable(hint == 1 ? 11 : 1)));
    for (int n = 1; n <= 6; ++n) {
        Face face;
        face.centerSymbols.assign(n, s);
        face.corners[2].symbol = s;
        CardCatalog c;
        c.add(std::make_unique<StarterCard>(1, "Start", face, Face{}));
        c.add(std::make_unique<ResourceCard>(2, "Blank", Kingdom::Plant, Face{}, Face{}));
        Board b;
        CHECK(b.placeStarter(c, 1, front));
        CHECK(goal.countMatches(b, c) == (n+1)/group);
        CHECK(b.place(c, 2, back, {1,1}));
        CHECK(goal.countMatches(b, c) == n/group && goal.score(b, c) == 2*(n/group));
    }
}
}  // namespace

TEST(objectives, diagonal87) { diagonal(87, 1, -1); }
TEST(objectives, diagonal88) { diagonal(88, 11, 1); }
TEST(objectives, diagonal89) { diagonal(89, 21, -1); }
TEST(objectives, diagonal90) { diagonal(90, 31, 1); }
TEST(objectives, shape91) { shape(91, 1, 11, 1, 1); }
TEST(objectives, shape92) { shape(92, 11, 31, -1, 1); }
TEST(objectives, shape93) { shape(93, 21, 1, 1, -1); }
TEST(objectives, shape94) { shape(94, 31, 21, -1, -1); }
TEST(objectives, triplet95) { symbols(95, Symbol::Fungi, 3, 1); }
TEST(objectives, triplet96) { symbols(96, Symbol::Plant, 3, 11); }
TEST(objectives, triplet97) { symbols(97, Symbol::Animal, 3, 21); }
TEST(objectives, triplet98) { symbols(98, Symbol::Insect, 3, 31); }
TEST(objectives, pair100) { symbols(100, Symbol::Manuscript, 2, 7); }
TEST(objectives, pair101) { symbols(101, Symbol::Inkwell, 2, 6); }
TEST(objectives, pair102) { symbols(102, Symbol::Quill, 2, 5); }

TEST(objectives, set99)
{
    const auto& goal = goals.at(99);
    CHECK(goal.matchesCardHint(*cards.findPlayable(41)));
    CHECK(!goal.matchesCardHint(*cards.findPlayable(1)));
    auto score = [&](int q, int ink, int m) {
        Face f;
        f.centerSymbols.assign(q, Symbol::Quill);
        f.centerSymbols.insert(f.centerSymbols.end(), ink, Symbol::Inkwell);
        f.centerSymbols.insert(f.centerSymbols.end(), m, Symbol::Manuscript);
        CardCatalog c;
        c.add(std::make_unique<StarterCard>(1, "Start", f, Face{}));
        Board b;
        CHECK(b.placeStarter(c, 1, front));
        return goal.score(b, c);
    };
    CHECK(score(1,1,0) == 0 && score(1,1,1) == 3 && score(2,3,2) == 6);
}

TEST(objectives, disjoint_and_extended)
{
    CHECK(maxDisjointMatches({{{1,1},{2,2},{3,3}}, {{1,1},{4,4}},
                              {{2,2},{5,5}}, {{3,3},{6,6}}}) == 3);
    struct Four final : PatternObjective {
        using PatternObjective::PatternObjective;
        bool matchesCardHint(const PlayableCard& c) const override { return c.kingdom() == Kingdom::Plant; }
    };
    const auto k = Kingdom::Plant;
    Four four(103, "Four", "Line", 7, {{{0,0},k}, {{1,1},k}, {{2,2},k}, {{3,3},k}});
    auto b = start();
    for (int i = 1; i <= 4; ++i) {
        CHECK(b.place(cards, 11, back, {i,i}));
        CHECK(four.score(b, cards) == (i == 4 ? 7 : 0));
    }
}

TEST(objectives, standard_patterns_against_search)
{
    std::mt19937 rng(340);
    std::array<int, 8> positive{};
    for (int sample = 0; sample < 1250; ++sample) {
        auto board = start();
        // A dense rotated grid provides both columns and diagonal runs.
        for (int radius = 1; radius <= 2; ++radius) {
            for (int u = -radius; u <= radius; ++u) {
                for (int v = -radius; v <= radius; ++v) {
                    if (std::max(std::abs(u), std::abs(v)) != radius) continue;
                    if (std::abs(u) == radius && std::abs(v) == radius) continue;
                    CHECK(board.place(cards, 1 + 10 * (rng() % 4), back, {u+v, u-v}));
                }
            }
            for (int u : {-radius, radius})
                for (int v : {-radius, radius})
                    CHECK(board.place(cards, 1 + 10 * (rng() % 4), back, {u+v, u-v}));
        }
        for (int id = 87; id <= 94; ++id) {
            const auto& goal = dynamic_cast<const PatternObjective&>(goals.at(id));
            int count = goal.countMatches(board, cards);
            CHECK(count == goal.PatternObjective::countMatches(board, cards));
            positive[id-87] += count > 0;
        }
    }
    for (auto n : positive) CHECK(n > 0);
}

TEST(objectives, boundary_runs_and_shared_cards)
{
    auto board = start();
    for (int i = 1; i <= Board::kBoardLimit; ++i)
        CHECK(board.place(cards, 1, back, {-i, i}));
    CHECK(goals.at(87).countMatches(board, cards) == 21);
    CHECK(goals.at(95).countMatches(board, cards) == 21);
    CHECK(goals.at(87).countMatches(board, cards) == 21);
    CHECK(!board.place(cards, 1, back, {-65,65}));

    auto column = start();
    for (int y = 1; y <= 15; y += 2) {
        CHECK(column.place(cards, 1, back, {-1,y}));
        CHECK(column.place(cards, y == 9 ? 21 : 11, back, {0,y+1}));
    }
    // One absent tip splits eight vertices into paths of lengths four and four.
    CHECK(goals.at(91).countMatches(column, cards) == 4);
}

TEST(objectives, same_kingdom_tips_use_general_search)
{
    auto board = start();
    // The tip of the left pair is also a primary vertex of the right pair.
    for (Coord p : {Coord{1,-1}, {1,1}, {2,2}, {2,4}, {3,5}}) {
        if (p == Coord{2,4}) CHECK(board.place(cards, 11, back, {1,3}));
        CHECK(board.place(cards, 1, back, p));
    }
    const LShapedObjective custom(200, Kingdom::Fungi, Kingdom::Fungi, {1,1});
    CHECK(custom.countMatches(board, cards) == 1);
}
