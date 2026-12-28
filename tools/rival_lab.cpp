#include "../tests/driver.hpp"
#include <iostream>
#include <string_view>
#include <memory>
#include <cstdlib>
using namespace forge;

// Deterministic, no renderer, no grants or state edits. 0 = base, 1..3 =
// TestPilot with different attack timings, 4..7 = front, field, heroes, arsenal.
// 8 = building and mining, 9 = defensive army, 10 = anti-air escort,
// 11 = retaliate at 45 seconds on both levels, just after the early taunt
// on Impossible. -2 selects 8..11. The player cannot depend on AI state.
// -3 tests the arsenal opener: 12,14 = opening strike. 13,15 = also attack
// and buy reinforcements. 14 and 15 are mirror matchups.
void openingStrike(Game& g,int i,bool reinforce){
    if(!i){
        // Default spawn positions are public. Superweapons remain visible
        // through fog, so the EMP can be aimed at an announced battery.
        auto* battery=g.first(1,K::Orbital);
        P target=battery&&g.shown(*battery)?battery->p:g.arena.bases[1];
        if(auto* gun=g.first(0,K::Pulse))g.use(gun->id,target);
        if(auto* gun=g.first(0,K::Orbital))g.use(gun->id,g.arena.bases[1]);
    }
    if(!reinforce||i%40!=0)return;
    if(auto* factory=g.first(0,K::Factory);factory&&factory->queue.empty())g.train(0,K::Tank,factory->id);
    if(auto* camp=g.first(0,K::Barracks);camp&&camp->queue.empty())g.train(0,i%80?K::Rocket:K::Skyguard,camp->id);
    if(i%400!=120)return;
    auto army=g.military(0);
    std::erase_if(army,[&](Id id){
        auto* u=g.find(id);
        return !u||u->target||u->order.type==Act::Advance||ship(u->kind)||transport(u->kind);
    });
    if(!army.empty())g.give(army,{Act::Advance,g.arena.bases[1]});
}
int main(int argc,char** argv){
    int level=argc>1?std::atoi(argv[1]):3;
    int low=argc>2?std::atoi(argv[2]):0,high=argc>2&&low>=0?low:7;
    if(low< -3)return 2;
    if(low==-3){low=12;high=15;}
    if(low==-2){low=8;high=11;}
    low=std::max(0,low);
    int limit=argc>3?std::atoi(argv[3]):570;
    int map=argc>4?std::atoi(argv[4]):-1;
    int team=argc>5?std::atoi(argv[5]):0;
    if(level<0||level>3||low>15||limit<1||limit>7200||map< -1||map>1||team<0||team>1){
        std::cerr<<"usage: rival_lab [level 0..3] [scenario -3..15] [seconds 1..7200] [map -1..1] [team 0..1] [--trace|--intel]\n";
        return 2;
    }
    bool trace=argc>6;
    bool detail=trace&&std::string_view(argv[6])=="--intel";
    std::cout<<"level,map,faction,scenario,seconds,winner,phase,showStart,paint,copies,parades,self,enemy,tech,pop,human,earned,orders,kills,lost,chat,focus,retreats,seen,power,aiValue,observedValue,trial,ranksLost,playerLaunches,ramOrders,wallRuns,breaches,fieldForts,crushed\n";
    for(int large=0;large<=1;++large)for(int test=low;test<=high;++test){
        if(map>=0&&large!=map)continue;
        Faction player=team?Faction::Gale:Faction::Seawall;
        const bool arsenal=test==7||test>=11;
        bool joint=(test>=4&&test<=7)||arsenal;
        auto keep=std::make_unique<Game>(level,true,false,joint,large!=0,arsenal,test==5,player,test>=14?player:rival(player),test==6);
        auto& g=*keep;
        TestPilot pilot(test==10?1:test-1);
        if(test==9)pilot.next=limit+1;
        if(!joint)g.use(g.first(0,K::MCV)->id);
        float heardAt=-1;
        auto& a=g.expert;
        auto& e=g.sides[1];
        size_t seenSites=g.houses.size();int fieldForts=0;
        auto report=[&]{
            std::cout<<level<<","<<large<<","<<team<<","<<test<<","<<int(g.clock)<<","<<g.winner<<","<<int(a.mode)<<","<<a.showStart
                <<","<<a.captures<<","<<a.replicas<<","<<a.parades<<","<<a.selfShots<<","<<a.enemyShots
                <<","<<g.technology(1)<<","<<e.pop<<","<<g.sides[0].pop<<","<<e.earned<<","<<g.brain.attacks<<","<<e.kills<<","<<e.losses
                <<","<<a.radio.size()<<","<<a.focusOrders<<","<<a.retreats<<","<<int(a.baseSeen)<<","<<e.power-e.used
                <<","<<int(a.strength)<<","<<int(a.opposition)<<","<<(a.trialUnit?1:0)<<","<<a.paradeLosses<<","<<g.launches[0]
                <<","<<g.brain.ramOrders<<","<<g.brain.wallRuns<<","<<g.brain.breaches
                <<","<<fieldForts<<","<<e.crushed<<std::endl;
        };
        for(int i=0;i<limit*20&&g.winner<0;++i){
            if((test>0&&test<4)||(test>=8&&test<=10))pilot.decide(g,i,test!=8,test==10);
            if(test>=12)openingStrike(g,i,test%2!=0);
            if(test==11&&i==45*20){
                for(auto k:{K::Pulse,K::Orbital})if(auto* gun=g.first(0,k))g.use(gun->id,g.arena.bases[1]);
                g.give(g.military(0),{Act::Advance,g.arena.bases[1]});
            }
            g.tick();g.sounds.clear();
            while(seenSites<g.houses.size()){
                auto& site=g.houses[seenSites++];if(site.fieldFort&&site.side==1)++fieldForts;
            }
            if(detail&&!a.radio.empty()&&a.radio.back().when>heardAt){
                heardAt=a.radio.back().when;
                auto p=a.radio.back().point;
                std::cerr<<"radio "<<heardAt<<"s "<<a.captures<<" painted, "<<a.replicas<<" copies, "
                    <<int(a.reproduced)<<" copied type, "<<a.trialPlant<<" trial factory, message at "<<p.x<<","<<p.z<<"\n";
            }
            if(trace&&i%400==399)report();
            if(detail&&i%60==59&&a.showing()){
                std::cerr<<int(g.clock)<<"s $"<<e.cash<<" rifles="<<g.count(1,K::Rifle)<<" eng="<<g.count(1,K::Engineer)
                    <<" order="<<a.engineer<<" target="<<a.prize;
                if(auto* u=g.find(a.engineer))std::cerr<<" at "<<int(u->p.x)<<","<<int(u->p.z)<<" -> "<<int(u->order.dest.x)<<","<<int(u->order.dest.z)<<" work="<<u->work;
                for(auto& s:a.observed)if(s.kind==K::Turret||s.id==a.prize)std::cerr<<" #"<<s.id<<"="<<int(s.kind)<<" ("<<s.p.x<<","<<s.p.z<<")";
                std::cerr<<"\n";
            }
        }
        report();
    }
}
