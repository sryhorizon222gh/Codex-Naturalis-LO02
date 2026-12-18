#include "core/cards.hpp"

#include <algorithm>
#include <stdexcept>
#include <tuple>
#include <utility>

namespace canopy {

bool operator==(Coord left, Coord right)
{
    return left.x == right.x && left.y == right.y;
}

bool operator<(Coord left, Coord right)
{
    return std::tie(left.y, left.x) < std::tie(right.y, right.x);
}

int count(const Counts& counts, Symbol symbol)
{
    const auto index = static_cast<std::size_t>(symbol);
    return index < counts.size() ? counts[index] : 0;
}

const Face& Card::face(Side side) const
{
    return faces[side == Side::Front ? 0 : 1];
}

namespace {

bool isHabitat(Symbol symbol)
{
    return symbol >= Symbol::Fern && symbol <= Symbol::Wind;
}

}  // namespace

Catalog::Catalog(std::vector<Card> cards) : cards_(std::move(cards))
{
    std::sort(cards_.begin(), cards_.end(), [](const Card& a, const Card& b) {
        return a.id < b.id;
    });
    for (std::size_t i = 0; i < cards_.size(); ++i) {
        const auto& card = cards_[i];
        if (card.id <= 0 || (i != 0 && cards_[i - 1].id == card.id) ||
            card.name.empty() || !isHabitat(card.habitat)) {
            throw std::invalid_argument("Invalid card ID, name or habitat.");
        }
        for (const auto& face : card.faces) {
            if (face.center == Symbol::Closed || face.points < 0 ||
                (face.bonus == Bonus::Evidence &&
                 (face.evidence < Symbol::Track || face.evidence > Symbol::Call))) {
                throw std::invalid_argument("Invalid face on card " + card.name);
            }
        }
    }
}

const Card& Catalog::at(CardId id) const
{
    const auto match = std::lower_bound(cards_.begin(), cards_.end(), id,
                                       [](const Card& card, CardId value) {
                                           return card.id < value;
                                       });
    if (match == cards_.end() || match->id != id) {
        throw std::out_of_range("Unknown card ID.");
    }
    return *match;
}

std::vector<CardId> Catalog::ids(Kind kind) const
{
    std::vector<CardId> result;
    for (const auto& card : cards_) {
        if (card.kind == kind) {
            result.push_back(card.id);
        }
    }
    return result;
}

}  // namespace canopy
