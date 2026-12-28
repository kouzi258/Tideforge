// Regression fixture. Orders use the same public surface as the interactive game.
#include "game.hpp"
#include <iostream>
#include <string_view>
using namespace forge;
namespace {
void harvest(bool large,int extras){
    Game g(-1,true,false,false,large);
    g.use(1);
    int drops=0,previous=0,paid=0;
    for(int i=0;i<2400;++i){
        g.tick();g.sounds.clear();
        auto* h=g.first(0,K::Base);if(!h||!h->ready())continue;
        if(!g.count(0,K::Refinery,true))g.train(0,K::Refinery);
        if(!h->queue.empty()&&h->queue.front().fraction>=1){
#ifdef LEGACY
            g.place(1,large?P{-178,4}:P{-39,-3});
#else
            g.place(1,g.arena.mines[0].pad);
#endif
        }
        if(g.count(0,K::Hauler)&&extras>0&&g.train(0,K::Hauler))--extras;
        if(paid!=g.sides[0].earned){
            if(drops>1&&drops<=7)std::cout<<" "<<(g.frame-previous)*timeStep;
            drops++;previous=g.frame;paid=g.sides[0].earned;
        }
    }
    std::cout<<" map="<<large<<" trucks="<<g.count(0,K::Hauler)<<" drops="<<drops<<" paid="<<paid<<"\n";
}
void rush(bool large,int player,int foe,int wave,int level,bool trace=false){
    Game g(level,true,false,false,large,false,false,Faction(player),Faction(foe));g.use(1);
    int launched=0,first=0,launchAt=0,peak=0,idle=0;float minHP=1;
    constexpr K build[]={K::Refinery,K::Plant,K::Airfield};
    int stage=0;
    for(int i=0;i<(trace?20000:12000)&&g.winner<0;++i){
        g.tick();g.sounds.clear();
        if(i%10)continue;
        if(trace&&i%600==0){
            const auto& ec=g.sides[1];int frontline=0,moving=0,ready=0;float closest=1000;
            for(auto& u:g.entities)if(u.side&&u.ready()&&militaryUnit(u.kind)){
                if(u.assault)++frontline;if(u.moving)++moving;
                if(u.spec().hit!=Hit::None){++ready;closest=std::min(closest,dist(u.p,g.arena.bases[0]));}
            }
            std::cout<<int(g.clock)<<" funds="<<ec.cash<<" hold="<<g.brain.savings<<" power="<<ec.used<<"/"<<ec.power
                <<" pop="<<ec.pop<<" armed="<<ready<<" assault="<<frontline<<" mobile="<<moving<<" nearest="<<int(closest)
                <<" factories="<<g.count(1,K::Refinery)<<" outposts="<<g.controlled(1)<<" tech="<<g.technology(1)
                <<" waves="<<g.brain.attacks<<"/"<<g.brain.airOrders<<"/"<<g.brain.seaOrders
                <<" shots="<<g.launches[1]<<" arm="<<g.count(1,K::Tank)<<"/"<<g.count(1,K::Flak)<<"/"<<g.count(1,K::Gunship)
                <<" q=";
            if(auto* hq=g.first(1,K::Base))for(auto& job:hq->queue)std::cout<<ix(job.kind)<<"/"<<int(job.fraction*100)<<",";
            std::cout<<"\n";
        }
        auto* base=g.first(0,K::Base);
        auto* enemy=g.first(1,K::Base);
        if(enemy)minHP=std::min(minHP,enemy->ratio());
        if(!base||!base->ready())continue;
        const auto& rival=g.sides[1];
        if(i>2000&&rival.cash>=3000&&rival.pop+rival.reserved<90&&!g.expert.showing()&&rival.reserved==0)idle++;
        if(stage<int(std::size(build))){
            K k=build[stage];
            if(base->queue.empty())g.train(0,k);
            else if(base->queue[0].fraction>=1){
                auto position=[&]()->Id{
                    if(k==K::Refinery){
#ifdef LEGACY
                        return g.place(1,large?P{-178,4}:P{-39,-3});
#else
                        return g.place(1,g.arena.mines[0].pad);
#endif
                    }
                    for(int r=7;r<=23;++r)for(int i=-r;i<=r;i++)for(auto off:{P{-float(r),float(i)},P{float(i),float(r)},P{float(i),float(-r)},P{float(r),float(i)}})
                        if(g.site(0,k,base->p+off).empty())return g.place(1,base->p+off);
                    return 0;
                };
                if(position())stage++;
            }
        }
        if(auto* f=g.producer(0,K::Gunship);f&&f->queue.empty())g.train(0,K::Gunship);
        Group wings;
        for(auto& e:g.entities)if(e.ready()&&!e.side&&e.kind==K::Gunship)wings.push_back(e.id);
        peak=std::max(peak,int(wings.size()));
        if(!first&&!wings.empty())first=g.frame;
        if(!launched&&int(wings.size())<wave)continue;
        if(!launched)launchAt=g.frame;
        launched=1;
        if(i%40==0&&!wings.empty()){
            Entity* goal=nullptr;int priority=0;
            for(auto& b:g.entities)if(b.side&&b.alive&&g.hasIntel(0,b)&&building(b.kind)){
                int p=command(b.kind)?100:b.kind==K::Plant?50:b.kind==K::Sam?30:0;
                if(p>priority){priority=p;goal=&b;}
            }
            if(goal)g.give(wings,{Act::Attack,goal->p,goal->id});
            else g.give(wings,{Act::Move,g.arena.bases[1]});
            for(Id id:wings)if(auto* e=g.find(id);e&&g.clock-e->lastHit<2&&e->cooldown<=0)g.use(id);
        }
    }
    auto& a=g.sides[1];
    std::cout<<"map="<<large<<" level="<<level<<" pair="<<player<<foe<<" wave="<<wave<<" first="<<first*timeStep<<" attack="<<launchAt*timeStep<<" peak="<<peak<<" winner="<<g.winner<<" t="<<g.clock<<" minCore="<<int(100*minHP)<<" aiCash="<<a.cash<<" idleRich="<<idle*.5<<" aiK="<<a.kills<<" lost="<<a.losses<<" refs="<<g.count(1,K::Refinery)<<" neutral="<<g.controlled(1)<<" aa="<<g.count(1,K::Sam)<<"/"<<g.count(1,K::Skyguard)<<"/"<<g.count(1,K::Flak)<<" speeches="<<g.expert.speeches<<"\n";
}
}
int main(int argc,char** argv){
    std::cout<<std::unitbuf;
    if(argc>1&&std::string_view(argv[1])=="ore"){for(bool l:{false,true})for(int extra:{0,2})harvest(l,extra);return 0;}
    if(argc==7){rush(std::atoi(argv[1])!=0,std::atoi(argv[2]),std::atoi(argv[3]),std::atoi(argv[4]),std::atoi(argv[5]),true);return 0;}
    if(argc==6){rush(std::atoi(argv[1])!=0,std::atoi(argv[2]),std::atoi(argv[3]),std::atoi(argv[4]),std::atoi(argv[5]));return 0;}
    for(bool l:{false,true})for(int p:{0,1})for(int wave:{2,4,7})rush(l,p,1-p,wave,3);
}
