#pragma once
#include "game.hpp"
namespace forge {
// Only used by the regression suites and the --check capture run. Start after
// a real rout. The live assessor must still scout, wait and authorize a show.
inline void decisiveBattle(Game& g){
    g.frame=3600;g.clock=g.frame*timeStep;
    Group targets;
    for(auto& e:g.entities)if(e.alive&&!e.side&&
        (militaryUnit(e.kind)||tower(e.kind)||superweapon(e.kind)||e.kind==K::Lab||e.kind==K::Academy))
        targets.push_back(e.id);
    for(Id id:targets){
        auto* target=g.find(id);if(!target)continue;
        Hit hit=flying(target->kind)?Hit::Flak:target->kind==K::Sub?Hit::Depth:Hit::Orbital;
        g.hit(id,0,1,hit,50000);
    }
    g.sides[0].cash=300;g.sides[1].cash=24000;
    auto* hq=g.first(0,K::Base);
    g.scans.push_back({0,1,K::Scout,hq->p,g.clock,32});
    g.brain.next=g.brain.combinedThink=g.brain.nextStrategic=g.clock+25;
    g.refresh();g.visibility();g.begin();
}
}
