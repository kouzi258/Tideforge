#include "game.hpp"
namespace forge {
// The open-tech start bypasses Gale's normal early lead. Replacements
// come out sooner, but still need working factories and a route to the front.
float Game::blitzRate(Faction faction){return faction==Faction::Gale?2.25f:1.75f;}
// Replace casualties through actual producers. A manual queue always takes
// priority. Population reservations, runway capacity, EMPs and captures still
// matter, even when neither commander needs to mine.
void Game::reinforce(int side){
    if(!blitz||!autoReinforce[side])return;
    struct Goal{K kind;int desired;};
    constexpr Goal combined[]={
        {K::Hero,1},{K::Tank,3},{K::Interceptor,2},{K::Cruiser,2},
        {K::Warden,3},{K::Siege,3},{K::Bomber,2},{K::Carrier,1},
        {K::Rocket,3},{K::Flak,2},{K::Gunship,2},{K::Frigate,1},
        {K::Medic,1},{K::Bombard,1},{K::Sentinel,1},{K::Sub,1},
        {K::Skyguard,1},{K::Barrage,2},{K::Seeker,1},{K::Cutter,1},
        {K::Mortar,1},{K::Gun,2},{K::Mariner,1},{K::Tender,1},
        {K::Marksman,1},{K::Mechanic,1},{K::Engineer,1},{K::Scout,1}
    };
    if(sides[side].pop+sides[side].reserved>=maxUnits)return;
    std::array<int,kinds> present{};
    for(auto& e:entities)if((e.alive||e.carrier)&&e.side==side){
        ++present[ix(e.kind)];
        for(auto& w:e.queue)++present[ix(w.kind)];
    }
    for(auto& f:entities)if(f.side==side&&f.ready()&&!f.silenced()&&productionSite(f.kind)&&f.queue.empty()){
        K choice=K::None;
        int best=0;
        for(auto [k,want]:combined)if(rule(k).factory==f.kind&&(!fixedWing(k)||f.slots<hangarSlots)){
            int need=(want-present[ix(k)])*100/want;
            if(need>best){best=need;choice=k;}
        }
        if(choice!=K::None&&train(side,choice,f.id))++present[ix(choice)];
    }
}
}
