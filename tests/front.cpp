#include "front_driver.hpp"
#include <iostream>
#include <memory>
using namespace forge;
int main(int argc,char**){
    int victories=0;
    for(int diff=0;diff<3;diff++){
        auto g=std::make_unique<Game>(diff,true,false,true);
        FrontPilot p;
        for(int i=0;i<6000&&g->winner==-1;i++){
            g->tick();p.decide(*g);g->sounds.clear();
            if(argc>1&&diff==1&&g->frame%80==0){
                std::cout<<g->clock<<"s  team "<<g->sides[0].pop<<"/"<<g->sides[1].pop<<" kills "<<g->sides[0].kills<<"/"<<g->sides[1].kills
                    <<" HQ "<<g->entities[0].hp<<"/"<<(g->first(1,K::Base)?g->first(1,K::Base)->hp:0)
                    <<" income "<<g->sides[0].earned<<" station "<<g->controlled(0)<<" shots "<<p.salvos<<" units";
                for(auto k:{K::Cruiser,K::Seeker,K::Gunship,K::Bomber,K::Lander,K::Tank}){
                    auto* e=g->first(0,k);
                    if(e)std::cout<<" "<<ix(k)<<"("<<int(e->p.x)<<","<<int(e->p.z)<<")";
                }
                std::cout<<"\n";
            }
        }
        if(g->winner==0)victories++;
        if(diff==1&&(g->winner!=0||p.landed!=2||p.emp==0||p.sona==0||p.salvos<2||g->sides[0].seaIncome<150||
                g->lastLanding.empty()||g->sides[0].cash<0||!g->count(0,K::Refinery)))return 1;
        std::cout<<"F5 diff "<<diff<<" winner "<<g->winner<<" time "<<g->clock<<" sea income "<<g->sides[0].seaIncome
            <<" kills "<<g->sides[0].kills<<"/"<<g->sides[1].kills<<" units "<<p.produced
            <<" orders "<<p.sorties<<" salvos "<<p.salvos<<" EMP "<<p.emp<<" sonar "<<p.sona<<" transports "<<p.landed<<"\n";
    }
    return victories>=2?0:2;
}
