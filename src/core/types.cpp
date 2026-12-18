#include "core/types.hpp"

#include <stdexcept>
#include <tuple>

namespace codex {

bool operator==(Coord a, Coord b) { return a.x == b.x && a.y == b.y; }
bool operator!=(Coord a, Coord b) { return !(a == b); }
bool operator<(Coord a, Coord b) { return std::tie(a.y, a.x) < std::tie(b.y, b.x); }

Symbol toSymbol(Kingdom k) { return static_cast<Symbol>(k); }
Symbol toSymbol(Object o) { return static_cast<Symbol>(4 + static_cast<int>(o)); }
bool isKingdom(Symbol s) { return s >= Symbol::Plant && s <= Symbol::Insect; }
bool isObject(Symbol s) { return s >= Symbol::Quill && s <= Symbol::Manuscript; }

const char* toString(Kingdom k) { return toString(toSymbol(k)); }
const char* toString(Object o) { return toString(toSymbol(o)); }

const char* toString(Symbol value)
{
    switch (value) {
        case Symbol::Plant: return "Plant";
        case Symbol::Animal: return "Animal";
        case Symbol::Fungi: return "Fungi";
        case Symbol::Insect: return "Insect";
        case Symbol::Quill: return "Quill";
        case Symbol::Inkwell: return "Inkwell";
        case Symbol::Manuscript: return "Manuscript";
    }
    return "Unknown";
}

const char* toString(PawnColor value)
{
    switch (value) {
        case PawnColor::Red: return "Red";
        case PawnColor::Blue: return "Blue";
        case PawnColor::Green: return "Green";
        case PawnColor::Yellow: return "Yellow";
    }
    return "Unknown";
}

const char* toString(RivalDifficulty value)
{
    switch (value) {
        case RivalDifficulty::Easy: return "Easy";
        case RivalDifficulty::Standard: return "Standard";
        case RivalDifficulty::Hard: return "Hard";
    }
    return "Unknown";
}

void ResourceBag::add(Symbol s, int amount)
{
    if (amount < 0) throw std::invalid_argument("Negative resource amount.");
    if (amount) counts_[s] += amount;
}

bool ResourceBag::remove(Symbol s, int amount)
{
    if (amount < 0 || amount > count(s)) return false;
    if (amount && (counts_.at(s) -= amount) == 0) counts_.erase(s);
    return true;
}

int ResourceBag::count(Symbol s) const
{
    const auto it = counts_.find(s);
    return it == counts_.end() ? 0 : it->second;
}

bool ResourceBag::contains(const ResourceBag& required) const
{
    for (const auto& [symbol, amount] : required) {
        if (count(symbol) < amount) return false;
    }
    return true;
}

ActionResult ActionResult::ok(std::optional<CardId> card, int points, std::optional<int> source)
{
    return {{}, card, points, source};
}

ActionResult ActionResult::fail(std::string error)
{
    return {std::move(error), {}, 0, {}};
}

}  // namespace codex
