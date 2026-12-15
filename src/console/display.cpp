#include "console/display.hpp"

#include "core/scoring.hpp"

#include <ostream>

namespace canopy::display {

void showFace(std::ostream& output, const Card& card, Side side, std::bitset<4> covered)
{
    const auto& face = card.face(side);
    auto label=face.base?baseName:symbolName;
    output << (side == Side::Front ? "f" : "b")
           << " [NW/NE/SE/SW ";
    for (std::size_t i = 0; i < face.ports.size(); ++i) {
        if (i != 0) {
            output << '/';
        }
        output << (covered.test(i) ? "covered" : label(face.ports[i]));
    }
    output << "; center " << label(face.center);
    for(auto s:face.extra) if(s!=Symbol::Blank) output<<"/"<<label(s);
    output<<']';
    if(face.base) {
        if(face.bonus==Bonus::Corners) output<<" 2 per covered corner";
        else if(face.bonus==Bonus::Evidence) output<<" 1 per visible "<<label(face.evidence);
        else output<<" +"<<face.points;
        for(int i=0;i<4;++i) if(face.cost[i]) output<<" | needs "<<face.cost[i]<<" "<<label(Symbol(i));
        return;
    }
    if (face.points != 0) {
        output << " +" << face.points;
    }
    if (face.bonus == Bonus::Corners) {
        output << " +1 per covered corner";
    } else if (face.bonus == Bonus::HabitatVariety) {
        output << " +1 per distinct neighboring habitat";
    } else if (face.bonus == Bonus::Evidence) {
        output << " +1 per visible " << symbolName(face.evidence) << " (max 3)";
    }
    if (face.nativeNeeded != 0 || face.nextNeeded != 0) {
        output << " | needs " << face.nativeNeeded << ' ' << symbolName(card.habitat);
        if (face.nextNeeded != 0) {
            output << " + " << face.nextNeeded << ' ' << symbolName(nextHabitat(card.habitat));
        }
    }
}

void showGoal(std::ostream& output, std::size_t id, bool solo, bool base)
{
    const auto& goal = (base ? baseGoals() : goals(true, solo)).at(id);
    output << goal.name << " | " << goal.points << " pts/group | " << goal.description << '\n';
}

}  // namespace canopy::display
