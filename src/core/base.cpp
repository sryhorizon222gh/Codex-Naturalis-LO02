#include "core/scoring.hpp"
#include <stdexcept>

namespace canopy {
namespace {
// Symbols 0..6 share the expansion's storage slots. 7 is open and 8 is hidden.
struct Row {
    int id, kingdom;
    const char *front, *back, *center, *cost;
    int printed, effect; // 4..6 object, 8 fixed, 9 per corner
};
constexpr Row rows[] = {
#include "base.inc"
};
static_assert(std::size(rows)==86);
}

const char* baseName(Symbol s)
{
    constexpr const char* labels[]{"Plant","Animal","Fungi","Insect","Quill","Inkwell","Manuscript","open","hidden"};
    return labels[static_cast<int>(s)];
}

Catalog baseCatalog()
{
    std::vector<Card> cards;
    for(const Row& r:rows) {
        Kind kind=r.id<=40 ? Kind::Field : r.id<=80 ? Kind::Survey : Kind::Base;
        Face front{},back{};
        front.base=back.base=true;
        for(int i=0;i<4;++i) {
            front.ports[i]=Symbol(r.front[i]-'0');
            back.ports[i]=Symbol(r.back[i]-'0');
            front.cost[i]=r.cost[i]-'0';
        }
        auto kingdom=Symbol(r.kingdom);
        if(kind==Kind::Base) {
            front.center=Symbol(r.center[0]-'0');
            for(int i=1;r.center[i];++i) front.extra.at(i-1)=Symbol(r.center[i]-'0');
        } else back.center=kingdom;
        front.points=r.printed;
        if(r.effect==9) front.bonus=Bonus::Corners;
        else if(r.effect!=8) {
            front.bonus=Bonus::Evidence;
            front.evidence=Symbol(r.effect);
        }
        std::string title=kind==Kind::Base ? "Starter" :
            std::string(baseName(kingdom))+(kind==Kind::Field?" Resource":" Gold");
        cards.push_back({r.id,title+" "+std::to_string(r.id),kind,kingdom,{front,back}});
    }
    return Catalog(std::move(cards));
}

const std::vector<Goal>& baseGoals()
{
    static const auto table=[] {
        std::vector<Goal> out;
        // Reference order: fungi, plant, animal, insect. Screen y grows down.
        const int primary[]{2,0,1,3}, secondary[]{0,3,2,1};
        for(int i=0;i<4;++i) {
            Symbol k=Symbol(primary[i]);
            int y=i%2?1:-1;
            HabitatPattern line{{{{0,0},k},{{-1,-y},k},{{1,y},k}}};
            out.push_back({std::string(baseName(k))+" line",y>0?"NW to SE, three consecutive":"SW to NE, three consecutive",2,{},{line},true});
        }
        for(int i=0;i<4;++i) {
            Symbol k=Symbol(primary[i]), other=Symbol(secondary[i]);
            int x=i%2?-1:1, y=i<2?1:-1;
            HabitatPattern elbow{{{{0,0},k},{{0,-2*y},k},{{x,y},other}}};
            std::string how=y>0?"Pair vertically, from lower ":"Pair vertically, from upper ";
            how+=x>0?(y>0?"SE ":"NE "):(y>0?"SW ":"NW ");
            out.push_back({std::string(baseName(k))+" L",how+baseName(other),3,{},{elbow},true});
        }
        auto quantity=[&](int index,int n){
            Counts required{};
            required[index]=n;
            out.push_back({baseName(Symbol(index)),std::to_string(n)+" identical symbols",2,required,{},true});
        };
        for(int k:primary) quantity(k,3);
        out.push_back({"Three objects","Quill + Inkwell + Manuscript",3,{0,0,0,0,1,1,1},{},true});
        for(int k:{6,5,4}) quantity(k,2);
        return out;
    }();
    return table;
}
} // namespace canopy
