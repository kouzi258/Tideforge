#pragma once
#include "game.hpp"
#include "objective_sweep.hpp"
#include "mineral_driver.hpp"
namespace forge {
// A human-equivalent attack uses earned doctrine points and casts on areas
// in the player's own vision. This driver never changes the simulation state.
inline void frontlineProtocols(Game& g){
    if(g.protocols[0].points()>0)
        for(int slot:{6,0,1,2,7})if(g.learnProtocol(0,protocolAt(g.factions[0],slot)))break;
    if(g.factions[0]!=Faction::Seawall)return;
    Entity* vanguard=nullptr;
    Entity* target=nullptr;
    for(auto& u:g.entities)if(u.ready()){
        if(u.side&&g.hasIntel(0,u)&&g.visible(u.p)&&!infantry(u.kind)&&(tower(u.kind)||militaryUnit(u.kind)))
            if(!target||target->spec().cost<u.spec().cost)target=&u;
        if(u.side||!militaryUnit(u.kind)||g.clock-u.lastHit>2.25f)continue;
        if(!vanguard||vanguard->p.x<u.p.x)vanguard=&u;
    }
    if(vanguard){
        g.castProtocol(0,ProtocolId::Dome,vanguard->p+P{2,0});
        g.castProtocol(0,ProtocolId::Swarm,vanguard->p);
        if(target)g.castProtocol(0,ProtocolId::EMP,target->p);
    }
}
// Uses the same economy, timings and player commands as an interactive skirmish.
struct TestPilot {
    ObjectiveSweep sweep;
    bool fortify=false;
    int train=0,stage=0,orders=0,next;
    explicit TestPilot(int strategy):next(55+strategy*28){}
    void decide(Game& g,int i,bool mobilize=true,bool airDefense=false){
        if(i%20||g.winner>=0)return;
        frontlineProtocols(g);
        struct Setup {K k;P p;};
        const Setup bases[]={{K::Refinery,{-39,-3}},{K::Plant,{-48,11}},{K::Barracks,{-27,0}},{K::Factory,{-45,20}},
            {K::Refinery,{-24,19}},{K::Academy,{-34,22}},{K::Plant,{-49,-3}},{K::Turret,{-30,10}},{K::Depot,{-22,9}},
            {K::Bastion,{-20,9}},{K::Turret,{-21,17}}};
        int stages=int(std::size(bases))-(fortify?0:2);
        const K mix[]={K::Rifle,K::Rocket,K::Tank,K::Scout,K::Rocket,K::Rifle,K::Gun,K::Tank,K::Rocket,K::Tank,K::Scout,K::Gun};
        auto* b=g.first(0,K::Base);
        if(!b)return;
        // A smaller opening treasury rewards screening the second mine.
        // During an attack keep the barracks supplied before committing to T2.
        bool defending=next>=1200;
        bool assault=g.arena.large&&!defending;
        // At 2,000 credits the factory would leave the first column undefended.
        // Send a barracks-supported opening, then pay for armored reinforcements.
        constexpr int firstColumn=12;
        bool screen=mobilize&&((g.arena.large&&stage==3&&train<(assault?firstColumn:2))||
            (!g.arena.large&&stage==4&&train<(defending?2:5)));
        if(stage<stages&&!screen){
            if(bases[stage].k==K::Refinery&&!reachMine(g,stage==0?1:2))return;
            if(b->queue.empty())g.train(0,bases[stage].k);
            else if(b->queue.front().fraction>=1){
                P anchor=g.arena.home(0,bases[stage].p);
                if(bases[stage].k==K::Refinery)anchor=g.arena.mines[stage==0?0:2].pad;
                if(g.place(b->id,anchor))stage++;
                else {
                    for(int r=1;r<=16;++r){
                        bool ok=false;
                        for(int z=-r;z<=r&&!ok;z++)for(int x=-r;x<=r;x++)if(g.place(b->id,anchor+P{float(x),float(z)})){++stage;ok=true;break;}
                        if(ok)break;
                    }
                }
            }
        }
        if(!mobilize)return;
        K nextRecruit=train<5?(train%2?K::Rocket:K::Rifle):mix[train%std::size(mix)];
        // On the long crossing, reinforce the first column with inexpensive
        // anti-armor squads instead of sending tanks one by one into the guns.
        if(g.arena.large&&(orders||assault)){
            constexpr K relief[]={K::Rocket,K::Rifle,K::Rocket,K::Rifle,K::Tank,K::Medic,K::Rocket,K::Scout};
            nextRecruit=relief[train%std::size(relief)];
        }
        if(airDefense&&train%4==1)nextRecruit=K::Skyguard;
        if(g.missing(0,nextRecruit)!=K::None||!g.producer(0,nextRecruit))
            nextRecruit=g.built(0,K::Barracks)?K::Rocket:K::Tank;
        int reserve=!screen&&stage<stages&&b->queue.empty()?rule(bases[stage].k).cost:0;
        if(defending&&stage>=3)for(auto& e:g.entities)if(e.ready()&&!e.side&&(e.kind==K::Factory||e.kind==K::Barracks)&&!e.hasRally)
            g.rally(e.id,g.arena.home(0,{-29,10}));
        if(i/20>32&&g.sides[0].cash>=reserve+rule(nextRecruit).cost&&g.requirement(0,nextRecruit).empty()&&g.train(0,nextRecruit))train++;
        if(i/20>=next&&(!assault||train>=firstColumn)){
            Group army=g.military(0);
            if(orders)std::erase_if(army,[&](auto id){auto* v=g.find(id);return v->target||v->p.x>-15;});
            if(!army.empty())g.give(army,{Act::Advance,g.arena.bases[1]});
            next=i/20+20;orders++;
        }
        if(i/20>50)for(auto& u:g.entities)if(!u.side&&u.alive&&u.kind<=K::Gun){
            if(u.order.type==Act::Idle&&u.p.x>-15&&!u.target){Id group[]={u.id};g.give(group,{Act::Advance,g.arena.bases[1]});}
            auto* t=g.find(u.target);
            if(!t||u.cooldown>0||t->gap(u.p)>u.range())continue;
            if(u.kind==K::Gun&&dist(t->p,u.p)>7)g.use(u.id,t->p);
            else if(u.kind==K::Scout||u.kind==K::Rifle||u.kind==K::Rocket)g.use(u.id);
        }
        if(orders)sweep.run(g);
    }
};
}
