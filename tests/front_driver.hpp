#pragma once
#include "game.hpp"
#include "objective_sweep.hpp"

namespace forge {
// A reproducible player for combined-arms testing and recording. Orders go
// through production, selection groups and abilities, without editing the map,
// inventories, damage values, AI or clock. Only visible targets may be focused.
struct FrontPilot {
    ObjectiveSweep sweep;
    int step=0,produced=0,salvos=0,emp=0,sona=0,landed=0,carried=0,sorties=0;
    Id shoreParty=0,airParty=0;
    float nextRaid=38;
    Group navy,escort;
    bool pressed=false,harbour=false,secondWave=false;
    void decide(Game& g){
        if(g.winner!=-1||g.frame%5)return;
        auto first=[&](K k){return g.first(0,k);};
        auto order=[&](Id id,Act type,P dest){return g.give(Group{id},{type,dest});};
        auto aimAt=[&](Entity& u,Entity& t){return g.give(Group{u.id},{Act::Attack,t.p,t.id});};
        auto extra=[&](K k){
            if(!g.requirement(0,k).empty())return false;
            auto* shop=g.producer(0,k);
            if(!shop||!shop->queue.empty())return false;
            return g.train(0,k);
        };
        if(!pressed){
            for(auto id:g.military(0)){
                auto* u=g.find(id);
                if(ship(u->kind)&&!transport(u->kind))navy.push_back(id);
                if(u->kind==K::Gunship||u->kind==K::Seeker||u->kind==K::Interceptor)escort.push_back(id);
            }
            g.give(navy,{Act::Move,relaySites[0]});
            g.use(first(K::Cutter)->id);
            shoreParty=first(K::Lander)->id;
            airParty=first(K::Lift)->id;
            carried=g.board(Group{first(K::Tank)->id,first(K::Flak)->id},shoreParty);
            g.train(0,K::Refinery);
            g.train(0,K::Bomber);
            g.train(0,K::Gun);
            g.train(0,K::Engineer);
            g.train(0,K::Rocket);
            pressed=true;
        }
        if(auto* tech=first(K::Engineer);tech&&tech->order.type!=Act::Engineer&&g.relays[0].alive&&g.relays[0].side!=0)
            g.use(tech->id,g.relays[0].p);
        if(g.clock>=8&&!harbour){
            if(auto* ferry=g.find(shoreParty);ferry&&ferry->occupied&&!g.reservedSeats(*ferry))
                if(g.use(shoreParty,{-23,-29})){harbour=true;landed++;}
        }
        if(g.clock>=9&&!secondWave){
            g.give(escort,{Act::Advance,{-4,-46}});
            secondWave=true;
        }
        if(g.clock>=20&&step<1){
            Group troops;
            for(auto& u:g.entities)if(u.alive&&!u.side&&infantry(u.kind)&&u.kind!=K::Engineer&&u.p.x<-19)troops.push_back(u.id);
            if(g.board(troops,airParty)>0)step=1;
        }
        if(step==1)if(auto* a=g.find(airParty);a&&a->occupied&&!g.reservedSeats(*a))
            if(g.use(airParty,{-10,-13})){step=2;landed++;}
        if(g.frame%20==0){
            if(auto* b=first(K::Base);b&&!b->queue.empty()&&b->queue.front().fraction>=1){
                P anchor=g.arena.mines[2].pad;
                for(int r=0;r<=8&&!b->queue.empty();++r)for(int x=-r;x<=r&&!b->queue.empty();x++)for(int z=-r;z<=r&&!b->queue.empty();z++){
                    P p=anchor+P{float(x),float(z)};
                    if(g.site(0,b->queue.front().kind,p).empty())g.place(b->id,p);
                }
            }
            constexpr K mix[]={K::Seeker,K::Tank,K::Rifle,K::Bomber,K::Rocket,K::Gun,K::Flak,K::Bomber,K::Interceptor,K::Tank,K::Rocket,K::Gunship};
            K next=mix[produced%std::size(mix)];
            if(fixedWing(next)&&!g.producer(0,next))next=K::Gunship;
            if(extra(next))produced++;
            if(g.clock>30&&g.sides[0].cash>510)extra(K::Rifle);
            if(g.clock>105&&g.sides[0].cash>2300)extra(K::Cruiser);
            for(auto& u:g.entities)if(!u.side&&u.ready()&&building(u.kind)&&u.ratio()<.71f&&!u.repair&&g.sides[0].cash>=90)g.repair(u.id);
        }
        if(g.clock>=nextRaid){
            Group ground,wing,surface;
            for(auto id:g.military(0)){
                auto* u=g.find(id);if(transport(u->kind)||u->order.type==Act::Board||u->order.type==Act::Salvo)continue;
                if(ship(u->kind)){
                    if(u->kind==K::Cruiser)order(u->id,Act::Advance,{36,-35});
                    else if(!u->target)surface.push_back(id);
                }else if(flying(u->kind))wing.push_back(id);
                else if(!u->target)ground.push_back(id);
            }
            if(!surface.empty())g.give(surface,{Act::Advance,portSites[1]});
            if(!ground.empty())g.give(ground,{Act::Advance,start[1]});
            if(!wing.empty())g.give(wing,{Act::Advance,start[1]});
            nextRaid=g.clock+17;sorties++;
        }
        auto* core=g.first(1,K::Base);
        if(core&&!g.shown(*core))core=nullptr;
        for(auto& u:g.entities)if(!u.side&&u.ready()&&militaryUnit(u.kind)&&!transport(u.kind)){
            if(u.order.type==Act::Board||u.order.type==Act::Salvo||u.silenced())continue;
            auto* t=g.find(u.target);
            if(t&&!g.shown(*t))t=nullptr;
            if(!u.cooldown){
                if(u.kind==K::Frigate&&g.clock>14){
                    if(g.use(u.id))sona++;
                }else if(u.kind==K::Seeker){
                    for(auto& v:g.entities)if(v.side&&v.alive&&g.shown(v)&&close(v.p,u.p,14)&&
                        (v.kind==K::Sam||v.kind==K::Flak||v.kind==K::Interceptor||ship(v.kind))){
                        if(g.use(u.id))emp++;break;
                    }
                }else if(rangedSkill(u.kind)){
                    auto* mark=core&&close(u.p,core->p,maxSkillRange(u.kind))?core:t;
                    if(mark&&close(u.p,mark->p,maxSkillRange(u.kind))&&dist(u.p,mark->p)>minSkillRange(u.kind)){
                        if(g.use(u.id,mark->p))salvos++;
                        continue;
                    }
                }else if(t&&u.kind!=K::Sub&&t->gap(u.p)<u.range())g.use(u.id);
            }
            if(core&&sorties&&targets(u.kind,K::Base)&&u.kind!=K::Cutter&&u.order.target!=core->id&&
                 (u.kind==K::Bomber||u.kind==K::Cruiser||u.kind==K::Gun||u.kind==K::Tank)){
                aimAt(u,*core);continue;
            }
            if(g.clock>41&&g.frame%40==0&&!t&&u.order.type==Act::Idle&&plane(u.kind)==Layer::Ground)
                order(u.id,Act::Advance,start[1]);
        }
        sweep.run(g);
    }
};
}
