#include "core/cards.hpp"

#include <algorithm>
#include <set>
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

const char* symbolName(Symbol symbol)
{
    switch (symbol) {
        case Symbol::Fern: return "Fern";
        case Symbol::Rain: return "Rain";
        case Symbol::Clay: return "Clay";
        case Symbol::Wind: return "Wind";
        case Symbol::Track: return "Track";
        case Symbol::Sketch: return "Sketch";
        case Symbol::Call: return "Call";
        case Symbol::Blank: return "open";
        case Symbol::Closed: return "closed";
    }
    return "?";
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

constexpr std::array<Symbol, 4> habitats{Symbol::Fern, Symbol::Rain, Symbol::Clay, Symbol::Wind};
constexpr std::array<Symbol, 3> signs{Symbol::Track, Symbol::Sketch, Symbol::Call};
constexpr std::array<Symbol, 4> openPorts{
    Symbol::Blank, Symbol::Blank, Symbol::Blank, Symbol::Blank
};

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
                face.nativeNeeded < 0 || face.nextNeeded < 0 ||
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

Symbol nextHabitat(Symbol habitat)
{
    return habitats[(static_cast<std::size_t>(habitat) + 1) % habitats.size()];
}

Catalog makeCatalog(bool atlas, bool solo)
{
    const std::array<const char*, 12> fieldNames{
        "Footpath", "Lookout", "Hide", "Creek Bend", "Field Post", "Gully",
        "Bank", "Clearing", "Ridge", "Nook", "Edge", "Crossing"
    };
    const std::array<const char*, 6> surveyNames{
        "Trail Census", "Habitat Link", "Sketch Study", "Transect Log", "Call Study", "Edge Study"
    };

    std::vector<Card> cards;
    auto add = [&](std::string name, Kind kind, Symbol habitat, Face front, Face back) {
        cards.push_back({static_cast<int>(cards.size()) + 1, std::move(name),
                         kind, habitat, {front, back}});
    };

    for (const auto habitat : habitats) {
        const auto prefix = std::string(symbolName(habitat)) + " ";
        const auto next = nextHabitat(habitat);
        add(prefix + "Camp", Kind::Base, habitat,
            Face{{habitat, Symbol::Track, next, Symbol::Closed}, habitat},
            Face{{next, Symbol::Blank, habitat, Symbol::Sketch}, next});

        const Face back{openPorts, habitat};
        for (std::size_t i = 0; i < (atlas ? 10 : fieldNames.size()); ++i) {
            Face front{openPorts};
            front.ports[i % 4] = habitat;
            front.ports[(i + 1) % 4] = signs[i % signs.size()];
            front.ports[(i + 2) % 4] = i % 3 == 0 ? Symbol::Closed : next;
            front.points = (i % 3 == 0 ? 2 : 1) - (atlas ? 1 : 0);
            add(prefix + fieldNames[i], Kind::Field, habitat, front, back);
        }

        for (std::size_t i = 0; i < surveyNames.size(); ++i) {
            Face front{openPorts, habitat, 2};
            front.ports[i % 4] = Symbol::Closed;
            front.ports[(i + 1) % 4] = i % 2 == 0 ? signs[(i / 2) % signs.size()] : next;
            front.points += i >= 4 ? 1 : 0;
            front.bonus = i % 2 == 0 ? Bonus::Evidence : Bonus::HabitatVariety;
            front.evidence = i % 2 == 0 ? signs[(i / 2) % signs.size()] : Symbol::Blank;
            front.nativeNeeded = i >= 4 ? 3 : 2;
            front.nextNeeded = i >= 2 ? 1 : 0;
            add(prefix + surveyNames[i], Kind::Survey, habitat, front, back);
        }
    }
    if (atlas) {
        // Original Atlas additions. IDs are local to this catalog.
        add("Estuary", Kind::Base, Symbol::Rain,
            Face{{Symbol::Rain, Symbol::Fern, Symbol::Call, Symbol::Blank}, Symbol::Clay},
            Face{{Symbol::Wind, Symbol::Blank, Symbol::Rain, Symbol::Track}, Symbol::Fern});
        add("Highland", Kind::Base, Symbol::Wind,
            Face{{Symbol::Clay, Symbol::Wind, Symbol::Sketch, Symbol::Blank}, Symbol::Rain},
            Face{{Symbol::Fern, Symbol::Call, Symbol::Blank, Symbol::Clay}, Symbol::Wind});
        for (const auto h : habitats) {
            const auto prefix = std::string(symbolName(h)) + " ";
            const Face back{openPorts, h};
            for (int i = 0; i < 3; ++i) {
                Face front{openPorts, Symbol::Blank, 1, Bonus::Corners};
                front.ports[i] = signs[i];
                front.ports[(i + 1) % 4] = Symbol::Closed;
                front.nativeNeeded = 2;
                front.nextNeeded = 1;
                add(prefix + "Link " + symbolName(signs[i]), Kind::Survey, h, front, back);
            }
            Face summit{openPorts, Symbol::Blank, 5};
            summit.nativeNeeded = solo ? 4 : 3;
            summit.nextNeeded = 1;
            summit.ports[2] = Symbol::Closed;
            add(prefix + "Summit", Kind::Survey, h, summit, back);
        }
    }
    Catalog result(std::move(cards));
    if (result.ids(Kind::Base).size() != (atlas ? 6U : 4U) ||
        result.ids(Kind::Field).size() != (atlas ? 40U : 48U) ||
        result.ids(Kind::Survey).size() != (atlas ? 40U : 24U)) {
        throw std::logic_error("Unexpected catalog size.");
    }
    return result;
}

}  // namespace canopy
