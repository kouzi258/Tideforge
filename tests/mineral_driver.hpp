#pragma once
#include "game.hpp"
namespace forge {
// Exercise the player-side expansion path. Use the same cash, vision, hauler
// production, movement, beacon deployment and pad checks as an interactive match.
inline int testMine(const Game& g,int number){
    return number==1?0:number==2?2:g.arena.large?7:4;
}
inline bool reachMine(Game& g,int number){
    const int index=testMine(g,number);
    const P pad=g.arena.mines[index].pad;
    if(g.refineryAt(index)||g.site(0,K::Refinery,pad).empty())return true;
    if(number==1)return false;
    if(number==2&&!g.arena.large){
        for(auto& e:g.entities)if(e.ready()&&!e.side&&!building(e.kind)&&!flying(e.kind)&&
            close(e.p,pad,4.5f)&&e.order.type==Act::Idle)g.give(Group{e.id},{Act::Move,pad+P{-7,4}});
        return false;
    }
    Entity* spare=nullptr;
    for(auto& e:g.entities)if(!e.side&&e.ready()&&e.kind==K::Hauler&&e.order.type!=Act::Mine&&e.orders.empty()){
        if(e.anchored&&close(e.p,pad,relayReach))return false;
        if(!e.anchored)spare=&e;
    }
    if(!spare){
        if(g.count(0,K::Hauler,true)==g.count(0,K::Hauler))g.train(0,K::Hauler);
        return false;
    }
    if(spare->order.type==Act::Move)return false;
    if(close(spare->p,pad,relayReach-1)&&dist(spare->p,pad)>7&&g.relayIssue(*spare).empty()){
        g.use(spare->id);return g.site(0,K::Refinery,pad).empty();
    }
    for(int i=0;i<18;++i){
        P goal=snapped(pad+aim(2*pi*i/18.f+angle(g.arena.bases[0]-pad))*11);
        auto sample=*spare;sample.p=goal;
        if(close(spare->p,goal,1)||!g.relayIssue(sample).empty())continue;
        if(g.give(Group{spare->id},{Act::Move,goal}))break;
    }
    return false;
}
}
