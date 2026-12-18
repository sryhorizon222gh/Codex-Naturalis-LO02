#pragma once

#include <array>
#include <cstddef>
#include <string>
#include <vector>

namespace canopy {

using CardId = int;

struct Coord {
    int x;
    int y;
};

bool operator==(Coord left, Coord right);
bool operator<(Coord left, Coord right);

// Clockwise from northwest; increase x to the right and y down.
inline constexpr std::array<Coord, 4> corners{{{-1, -1}, {1, -1}, {1, 1}, {-1, 1}}};

enum class Symbol { Fern, Rain, Clay, Wind, Track, Sketch, Call, Blank, Closed };
enum class Kind { Base, Field, Survey };
enum class Side { Front, Back };
enum class Bonus { None, Evidence, Corners };
using Counts = std::array<int, 7>;

int count(const Counts& counts, Symbol symbol);

struct Face {
    std::array<Symbol, 4> ports;
    Symbol center = Symbol::Blank;
    int points = 0;
    Bonus bonus = Bonus::None;
    Symbol evidence = Symbol::Blank;
    std::array<Symbol,2> extra{Symbol::Blank,Symbol::Blank};
    std::array<int,4> cost{};
    std::array<Symbol,3> centers() const { return {center,extra[0],extra[1]}; }
};

struct Card {
    CardId id;
    std::string name;
    Kind kind;
    Symbol habitat;
    std::array<Face, 2> faces;

    const Face& face(Side side) const;
};

class Catalog {
public:
    explicit Catalog(std::vector<Card> cards);
    const Card& at(CardId id) const;
    std::vector<CardId> ids(Kind kind) const;

private:
    std::vector<Card> cards_;
};

Catalog baseCatalog();
const char* baseName(Symbol);

}  // namespace canopy
