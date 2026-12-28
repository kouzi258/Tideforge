#include "driver.hpp"
#include "observe_diagnostic.hpp"
#include <iostream>
#include <memory>
#include <stdexcept>
using namespace forge;
namespace {
void check(bool ok,const char* error){if(!ok)throw std::runtime_error(error);}
struct Report {int outcome=-1;bool mined=false,missile=false,healed=false,skills=false;};
Report match(bool large,int level,bool attack){
    auto game=std::make_unique<Game>(level,true,false,true,large,false,true);
    auto& g=*game;
    check(g.field&&!g.arsenal&&g.joint&&!g.drill&&g.mist,"incorrect game mode");
    for(int side:{0,1}){
        check(g.technology(side)==3&&g.sides[side].online()&&g.count(side,K::Hauler)==1,"starting economy");
        check(g.sides[side].pop==14&&g.count(side,K::Lift)==1,"starting troop count");
        for(auto k:platoon){
            auto* unit=g.first(side,k);
            check(unit&&g.grid.pass(unit->p),"incomplete or inaccessible platoon");
            check(g.first(1-side,k)->p==unit->p*(-1),"opening geometry is asymmetric");
        }
    }
    Report result;ObjectiveSweep sweep;
    int bought=0;
    constexpr K reinforcements[]={K::Rocket,K::Medic,K::Mortar,K::Warden,K::Skyguard,K::Rifle,K::Sapper,K::Mortar};
    int next=0;
    // The large map now includes additional bases and offshore holdings.
    for(int tick=0;tick<(large?30000:14400)&&g.winner==-1;tick++){
        g.tick();g.sounds.clear();
        if(tick%10)continue;
        for(auto& s:g.sides)check(s.cash>=0&&s.spent>=0&&s.reserved+s.pop<=maxUnits,"invalid economy");
        for(auto& m:g.traps)if(m.side)result.mined=true;
        for(auto& u:g.entities)if(u.side&&u.alive&&infantry(u.kind)){
            if(u.kind==K::Medic&&(u.work>0||u.cooldown>0))result.healed=true;
            if(u.kind==K::Skyguard&&u.lastFire>0)result.missile=true;
            if(u.kind>=K::Medic&&u.cooldown>0)result.skills=true;
        }
        if(!attack)continue;
        frontlineProtocols(g);
        // Invest in the near expansion. Large-map reinforcements must cross
        // the full map, so a lone harvester cannot fund a long campaign.
        if(auto* hq=g.first(0,K::Base)){
            if(hq->queue.empty()){
                if(g.count(0,K::Refinery)<2){if(reachMine(g,2))g.train(0,K::Refinery,hq->id);}
                else if(g.count(0,K::Barracks)<2)g.train(0,K::Barracks,hq->id);
            }else if(hq->queue.front().fraction>=1){
                K kind=hq->queue.front().kind;
                P p=g.arena.home(0,kind==K::Refinery?P{-20,18}:P{-18,12});
                if(kind==K::Refinery)p=g.arena.mines[2].pad;
                for(int r=0;r<=8&&!hq->queue.empty();++r)
                    for(int x=-r;x<=r&&!hq->queue.empty();++x)
                        for(int z=-r;z<=r;++z)if(g.place(hq->id,p+P{float(x),float(z)}))break;
            }
        }
        // The infantry offensive has secured the land base. A helicopter
        // must now check the offshore ore platforms that infantry cannot reach.
        if(sweep.cleared&&g.count(0,K::Gunship,true)<3)g.train(0,K::Gunship);
        if(g.count(0,K::Refinery,true)>=2&&(!sweep.cleared||g.sides[0].pop<24))for(auto& b:g.entities)if(!b.side&&b.ready()&&b.kind==K::Barracks&&b.queue.size()<2){
            if(g.train(0,reinforcements[bought%std::size(reinforcements)],b.id))bought++;
        }
        if(large&&tick==0){
            auto* sapper=g.first(0,K::Engineer);
            auto& relay=g.relays.front();
            if(sapper)g.give(Group{sapper->id},{Act::Engineer,relay.p,relay.id});
        }
        if(tick>=next){
            Group ready;
            for(auto& v:g.entities)if(v.alive&&!v.side&&infantry(v.kind)&&v.order.type==Act::Idle)ready.push_back(v.id);
            if(ready.size()>=3)g.give(ready,{Act::Advance,g.arena.bases[1]});
            next=tick+200;
        }
        for(auto& u:g.entities)if(!u.side&&u.ready()&&infantry(u.kind)&&u.cooldown<=0){
            if(u.kind==K::Medic)g.use(u.id);
            if(u.kind==K::Engineer&&u.order.type!=Act::Engineer){
                for(auto& b:g.entities)if(b.side&&b.ready()&&building(b.kind)&&close(b.p,u.p,13)&&
                        g.engineerIssue(u,b).empty()&&g.give(Group{u.id},{Act::Engineer,b.p,b.id}))break;
            }
            if(!u.target||!g.find(u.target))continue;
            if(braced(u.kind)||u.kind==K::Warden||u.kind==K::Sapper)g.use(u.id);
        }
        sweep.run(g);
    }
    if(g.winner<0)showBattle(g);
    result.outcome=g.winner;
    std::cout<<"Field "<<(large?"strait":"bay")<<" difficulty "<<level<<(attack?" attack":" defence")
        <<" winner="<<g.winner<<" elapsed="<<g.clock<<" AI purchases="<<g.brain.purchased<<" waves="<<g.brain.attacks
        <<" mines="<<result.mined<<" triage="<<result.healed<<" skills="<<result.skills<<" kills="<<g.sides[0].kills
        <<"/"<<g.sides[1].kills<<" income="<<g.sides[0].earned<<"/"<<g.sides[1].earned<<std::endl;
    check(g.sides[0].earned>0&&g.sides[1].earned>0,"no mineral income");
    check(g.brain.purchased>0,"opponent never recruited");
    return result;
}
}
int main(){
    try{
        bool triage=false;
        for(bool large:{false,true}){
            auto standard=match(large,1,false);
            check(standard.mined&&standard.skills,"AI did not use field abilities");
            check(standard.outcome==1,"AI could not break a static defence");
            auto rush=match(large,0,true);
            check(rush.outcome==0,"an infantry offensive could not win a practice battle");
            auto hard=match(large,2,true);
            check(hard.outcome!=-1,"battle did not finish");
            triage|=standard.healed||hard.healed;
        }
        check(triage,"AI never performed triage");
    }catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<'\n';return 1;}
}
