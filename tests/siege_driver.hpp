#pragma once
#include "game.hpp"
#include "objective_sweep.hpp"
#include "driver.hpp"
#include "mineral_driver.hpp"
namespace forge {
// Ordinary player orders for a research-first opening or a fortified defense.
struct Entrenched {
    ObjectiveSweep sweep;
    int recruit=0;
    bool rush=false,heroFund=false;
    void run(Game& g,int i){
        if(i%10||g.winner>=0)return;
        frontlineProtocols(g);
        auto* hq=g.first(0,K::Base);if(!hq)return;
        struct Item{K type;int count;P at;};
        constexpr Item regular[]={
            {K::Refinery,1,{-88,1}},{K::Plant,1,{-93,16}},{K::Barracks,1,{-78,9}},
            {K::Refinery,2,{-72,25}},{K::Factory,1,{-82,24}},{K::Turret,1,{-72,16}},{K::Refinery,3,{-94,2}},
            {K::Plant,2,{-93,9}},{K::Academy,1,{-86,31}},
            {K::Sam,1,{-78,20}},{K::Depot,1,{-72,11}},{K::Plant,3,{-96,24}},
            {K::Sam,2,{-71,21}},{K::Lab,1,{-84,7}},{K::Turret,2,{-69,23}},
            {K::Plant,4,{-75,30}},{K::Sam,3,{-75,6}},{K::Turret,3,{-70,4}},
            {K::Plant,5,{-92,32}},{K::Bastion,1,{-72,12}},{K::Pulse,1,{-93,38}},{K::Orbital,1,{-95,-6}},{K::Plant,6,{-82,36}},{K::Citadel,1,{-74,17}}
        };
        constexpr Item quick[]={
            {K::Refinery,1,{-88,1}},{K::Plant,1,{-93,16}},{K::Refinery,2,{-72,25}},{K::Barracks,1,{-81,28}},
            {K::Refinery,3,{-94,2}},{K::Turret,1,{-72,16}},{K::Turret,2,{-75,8}},
            {K::Sam,1,{-81,10}},{K::Academy,1,{-86,30}},{K::Plant,2,{-93,9}},{K::Lab,1,{-84,7}},
            {K::Plant,3,{-95,24}},{K::Pulse,1,{-72,24}},{K::Orbital,1,{-85,24}},
            {K::Plant,4,{-77,10}},{K::Plant,5,{-97,14}},{K::Sam,2,{-89,27}},{K::Airfield,1,{-78,34}},{K::Factory,1,{-74,12}},
            {K::Depot,1,{-71,8}},{K::Bastion,1,{-68,15}}
        };
        auto plan=rush?std::span<const Item>(quick):std::span<const Item>(regular);
        int reserve=0;
        if(heroFund&&g.built(0,K::Lab)&&g.built(0,K::Barracks)&&!g.count(0,K::Hero,true)&&g.sides[0].online())return;
        auto& funds=g.sides[0];
        if(!funds.online()&&hq->lane(K::Plant)<0)g.train(0,K::Plant);
        // Operate each construction line using its own paid job.
        for(bool defense:{false,true}){
            int slot=hq->lane(defense?K::Wall:K::Plant);
            if(slot>=0){
                if(hq->queue[slot].fraction<1)continue;
                K k=hq->queue[slot].kind;
                bool placed=false;
                for(auto& it:plan)if(k==it.type&&(g.count(0,k)<it.count||(k==K::Plant&&!funds.online()))){
                    P center=g.arena.bases[0]+(it.at-P{-84,16});
                    if(k==K::Refinery)center=g.arena.mines[testMine(g,it.count)].pad;
                    for(int r=0;r<=(k==K::Refinery?0:24)&&!placed;r++)
                        for(int z=-r;z<=r&&!placed;z++)for(int x=-r;x<=r;x++){
                            if(std::max(std::abs(x),std::abs(z))!=r)continue;
                            P p=center+P{float(x),float(z)};
                            if(!g.site(0,k,p).empty())continue;
                            if(auto id=g.place(hq->id,p,k)){
                                if(k==K::Factory||k==K::Barracks)g.rally(id,g.arena.bases[0]+P{13,-1});
                                placed=true;break;
                            }
                        }
                    break;
                }
                if(!placed)g.cancel(hq->id,slot);
                continue;
            }
            if(defense&&(g.count(0,K::Refinery)<2||!funds.online()))continue;
            for(auto& it:plan)if(defensiveKit(it.type)==defense&&g.count(0,it.type)<it.count&&g.missing(0,it.type)==K::None){
                if(it.type==K::Refinery&&!reachMine(g,it.count)){reserve=rule(K::Hauler).cost;break;}
                int cost=rule(it.type).cost;
                if(g.sides[0].cash<reserve+cost||!g.train(0,it.type))reserve=std::max(reserve,cost);
                break;
            }
        }
        for(auto& u:g.entities)if(!u.side&&u.ready()){
            if(building(u.kind)&&u.ratio()<.92f&&!u.repair)g.repair(u.id);
            if(u.target&&u.cooldown==0&&braced(u.kind))g.use(u.id);
        }
        if(g.clock>=(g.arena.large?960:700)||rush){
            for(K k:{K::Pulse,K::Orbital})if(auto* u=g.first(0,k);u&&g.powered(*u)&&!u->cooldown){
                if(rush&&k==K::Pulse&&!g.launches[0]){
                    auto* gun=g.first(0,K::Orbital);
                    if(!gun||!g.powered(*gun)||gun->cooldown>4)continue;
                }
                if(k==K::Pulse||g.clock>=(g.arena.large?964:704)||rush)g.use(u->id,sweep.center(g));
            }
            if(i%300==0&&(!rush||g.launches[0]>=2)&&!sweep.cleared)
                g.give(g.military(0),{Act::Advance,g.arena.bases[1]});
            sweep.run(g);
        }
        auto& eco=g.sides[0];
        if(eco.pop+eco.reserved>=48)return;
        if(rush&&g.built(0,K::Orbital)&&g.count(0,K::Rocket,true)<10&&eco.cash>=reserve+rule(K::Rocket).cost)
            g.train(0,K::Rocket);
        if(rush&&g.built(0,K::Orbital)&&g.built(0,K::Factory)&&g.count(0,K::Bombard,true)<4&&eco.cash>=reserve+rule(K::Bombard).cost)
            g.train(0,K::Bombard);
        if(rush&&g.built(0,K::Airfield)&&g.count(0,K::Gunship,true)<(sweep.cleared?10:3)&&eco.cash>reserve+rule(K::Gunship).cost)
            g.train(0,K::Gunship);
        if(!rush&&g.count(0,K::Barracks)&&g.clock>95&&g.clock<185&&g.count(0,K::Rocket,true)<7)
            g.train(0,K::Rocket);
        if(!rush&&g.count(0,K::Barracks)&&g.clock>45&&g.clock<65&&
           !g.count(0,K::Engineer,true)&&!g.controlled(0))
            g.train(0,K::Engineer);
        if(!rush)if(auto* engineer=g.first(0,K::Engineer);engineer&&engineer->order.type==Act::Idle){
            auto& station=g.relays[2];
            if(station.alive&&station.side!=0)g.give(Group{engineer->id},{Act::Engineer,station.p,station.id});
        }
        if(!rush&&recruit>=10&&heroFund&&!g.built(0,K::Lab))return;
        if(rush&&recruit>=9&&(!g.built(0,K::Orbital)||!g.built(0,K::Pulse)||g.count(0,K::Bombard,true)<3))return;
        constexpr K mix[]={K::Rocket,K::Flak,K::Tank,K::Rifle,K::Barrage,K::Gun,K::Mechanic,K::Siege,
            K::Rocket,K::Marksman,K::Siege,K::Barrage,K::Gun,K::Rocket,K::Flak,K::Gun};
        K k=rush&&recruit<9?(recruit%2?K::Rocket:K::Rifle):mix[recruit%std::size(mix)];
        // Sustain the infantry screen while saving for the late-game buildings.
        if(!rush&&!heroFund&&recruit%4==3)k=K::Medic;
        if(g.missing(0,k)!=K::None)k=g.technology(0)>1?K::Gun:K::Rocket;
        if(eco.cash>=reserve+rule(k).cost&&g.requirement(0,k).empty()&&g.train(0,k))++recruit;
    }
};
}

