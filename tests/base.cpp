#include "core/game.hpp"
#include "console/console.hpp"
#include "test.hpp"
#include <sstream>
#include <iostream>
using namespace canopy;

void fixtures()
{
    auto cat=baseCatalog();
    CHECK(cat.ids(Kind::Base).size()==6 && cat.ids(Kind::Field).size()==40);
    CHECK(cat.ids(Kind::Survey).size()==40 && baseGoals().size()==16);
    Market supply(cat,shuffledSupply(cat,123));
    while(auto k=supply.topKingdom(cat,Kind::Field)) {
        CHECK(!supply.visible(Source::FieldDeck));
        CHECK(cat.at(*supply.draw(Source::FieldDeck)).habitat==*k);
    }
    CHECK(!supply.canDraw(Source::FieldDeck));
    Board start;
    start.start(cat,85,Side::Front);
    CHECK((start.visible(cat)==Counts{1,1,0,1,0,0,0}));
    CHECK(!start.inspect(cat,1,Side::Back,{1,1}));
    CHECK(start.inspect(cat,1,Side::Front,{-1,-1}));
    CHECK(!start.inspect(cat,41,Side::Front,{-1,-1}));

    // Two neighbours, three fungi and one animal before placing card 44.
    Board b;
    b.start(cat,83,Side::Back);
    CHECK(b.place(cat,1,Side::Back,{-1,1}));
    CHECK(b.place(cat,2,Side::Back,{1,1}));
    CHECK(b.place(cat,3,Side::Back,{-2,2}));
    auto p=b.place(cat,44,Side::Front,{0,2});
    CHECK(p && p.points==4 && p.covered.size()==2 && p.after==b.visible(cat));

    Board line;
    line.start(cat,81,Side::Back);
    CHECK(line.place(cat,1,Side::Back,{1,-1}));
    CHECK(line.place(cat,2,Side::Back,{2,-2}));
    CHECK(scoreGoal(cat,line,baseGoals()[0]).points==0);
    CHECK(line.place(cat,3,Side::Back,{3,-3}));
    CHECK(scoreGoal(cat,line,baseGoals()[0]).points==2);

    auto camp=cat.at(81);
    auto& f=camp.faces[0];
    f.ports.fill(Symbol::Track);
    f.center=Symbol::Clay;
    f.extra={Symbol::Clay,Symbol::Rain};
    auto gold=cat.at(41);
    Catalog fixture({camp,gold});
    Board items;
    items.start(fixture,81,Side::Front);
    auto score=items.place(fixture,41,Side::Front,{1,1});
    CHECK(score && score.points==4 && score.after[4]==4);
    std::istringstream in("base\n1\nTest\nb\n1\nq\nq\n");
    std::ostringstream out;
    runConsole(in,out,42,{});
    CHECK(out.str().find("Lock starter")<out.str().find("Opening hand"));
    CHECK(out.str().find("Round 1")!=std::string::npos);
}

void complete(int seats,Opponent level)
{
    std::vector<std::string> names;
    for(int i=0;i<seats;++i) names.push_back(std::to_string(i));
    Game game(names,345,RuleConfig::foundation(level));
    while(game.phase()==Phase::Setup) CHECK(game.setup(game.actor(),Side::Back,0));
    int turns=0;
    while(!game.result() && turns++<250) {
        switch(game.phase()) {
        case Phase::Place: {
            const auto& p=game.activePlayer();
            if(game.canRest()) { CHECK(game.rest(game.actor())); break; }
            auto id=p.hand.front();
            auto moves=p.board.previews(game.catalog(),id,Side::Back);
            CHECK(!moves.empty());
            CHECK(game.place(game.actor(),id,Side::Back,moves.front().first));
            break;
        }
        case Phase::Draw:
            for(auto src:drawSources) if(game.market().canDraw(src)) {
                CHECK(game.draw(game.actor(),src));break;
            }
            break;
        case Phase::Rival: CHECK(game.playRival());break;
        default: CHECK(false);
        }
    }
    CHECK(game.result() && !game.result()->winners.empty());
    if(seats>1) CHECK(game.endReason()==EndReason::EmptyDecks);
}

int main()
{
    try {
        fixtures();
        for(int i=1;i<=3;++i) complete(1,Opponent(i));
        for(int i=2;i<=4;++i) complete(i,Opponent::Ranger);
    } catch(const std::exception& e) { std::cerr<<e.what(); return 1; }
}
