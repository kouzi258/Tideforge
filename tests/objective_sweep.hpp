#pragma once
#include "game.hpp"

namespace forge {
// Player-side follow-through for scripted attack tests and the recording pilot.
// It starts only after the public spawn has been scouted and cleared. The
// observation gate and the command surface are the same as in a skirmish.
struct ObjectiveSweep {
    bool cleared=false;
    int next=0;
    P aim{};
    void run(Game& g){
        if(g.winner>=0)return;
        const P spawn=g.arena.bases[1];
        if(!cleared){
            if(!g.canSee(0,spawn))return;
            for(auto& v:g.entities)if(v.alive&&v.side&&g.hasIntel(0,v)&&command(v.kind)&&close(v.p,spawn,6))return;
            cleared=true;
        }
        std::vector<const Entity*> sites;
        for(auto& v:g.entities)if(v.alive&&v.side&&g.hasIntel(0,v)&&keepsInPlay(v.kind))sites.push_back(&v);
        if(!sites.empty())aim=sites.front()->p;
        for(auto& u:g.entities){
            if(u.side||!u.ready()||!militaryUnit(u.kind)||transport(u.kind)||u.servicing()||u.committing()||
                u.spec().hit==Hit::None||u.order.type==Act::Engineer||u.order.type==Act::Board)continue;
            const Entity* objective=nullptr;float best=1e7f;
            for(auto* v:sites)if(g.eligible(u,*v)){
                float score=v->gap(u.p)-(tower(v->kind)?5.f:0.f)-2*(1-v->ratio());
                if(score<best){best=score;objective=v;}
            }
            if(objective){
                if(u.order.type!=Act::Attack||u.order.target!=objective->id)
                    g.give(Group{u.id},{Act::Attack,objective->p,objective->id});
                continue;
            }
            if(u.target||(u.order.type==Act::Advance&&u.moving&&!close(u.order.dest,spawn,3)))continue;
            static constexpr P ring[]={{0,24},{0,-24},{-24,0},{24,0},{-21,-21},{21,-21},{21,21},{-21,21},
                                      {0,43},{0,-43},{-42,0},{42,0},{-28,36},{-28,-36},{28,36},{28,-36}};
            int rim=g.arena.large?int(std::size(ring)):8;
            int choices=1+rim+int(g.arena.mines.size());
            for(int tries=0;tries<choices;tries++){
                int n=next++%choices;
                P target=n==0?g.arena.ports[1]:n<=rim?spawn+ring[n-1]:g.arena.mines[n-rim-1].pad;
                if(!g.arena.inside(target)||g.canSee(0,target))continue;
                P goal=g.destination(u.kind,target,ship(u.kind)?32:12);
                if(goal!=World::invalid&&g.give(Group{u.id},{Act::Advance,goal}))break;
            }
        }
    }
    P center(const Game& g)const{return cleared&&aim!=P{}?aim:g.arena.bases[1];}
};
}
