#include "game.hpp"
#include "baselines.hpp"
#include <iostream>
#include <memory>
#include <stdexcept>
using namespace forge;
namespace {
void require(bool ok,const char* reason){if(!ok)throw std::runtime_error(reason);}
std::unique_ptr<Game> duel(){
    auto g=std::make_unique<Game>(-1,true);
    g->begin();
    return g;
}
void destroy(Game& g,Id id){
    auto* target=g.find(id);
    require(target!=nullptr,"live target expected");
    g.hit(id,0,1-target->side,Hit::Cannon,100000);
    require(!g.find(id),"lethal hit did not destroy target");
}
void barracksSurvive(){
    auto g=duel();
    auto barracks=g->spawn(1,K::Barracks,{46,-13});
    destroy(*g,g->first(1,K::MCV)->id);
    g->tick();
    require(g->winner<0,"losing the command vehicle cannot end a game with a surviving barracks");
    destroy(*g,barracks);
    g->tick();
    require(g->winner==0,"the last permanent structure must decide the game");
}
void protectPermanentSites(){
    for(int s:{0,1})for(K k:{K::Plant,K::Refinery,K::Factory,K::Barracks,K::Depot,K::Shipyard,K::Airfield,
                            K::Turret,K::Sam,K::Bastion,K::Citadel,K::Academy,K::Lab,K::Orbital,K::Pulse}){
        auto g=duel();
        auto last=g->spawn(s,k,k==K::Shipyard?P{60,40}:P{46,3});
        destroy(*g,g->first(s,K::MCV)->id);
        g->tick();require(g->winner<0,"a player-built structure in the field was ignored");
        destroy(*g,last);g->tick();
        require(g->winner==1-s,"army alone cannot keep a side in play");
    }
}
void mobileCommand(){
    auto g=duel();Id first=g->first(1,K::MCV)->id;
    require(g->use(first),"deploy first vehicle");
    for(int i=0;i<62;i++)g->tick();
    require(g->find(first)->kind==K::Base&&g->use(first),"pack deployed base");
    for(int i=0;i<62;i++)g->tick();
    require(g->winner<0&&g->find(first)->kind==K::MCV,"survive rolling up the last HQ");
    auto backup=g->spawn(1,K::MCV,{58,-17});
    destroy(*g,first);g->tick();require(g->winner<0,"backup MCV still afloat");
    destroy(*g,backup);g->tick();require(g->winner==0,"final MCV removed");
}
void auxiliarySites(){
    auto g=duel();auto plant=g->spawn(0,K::Plant,{-46,11});
    g->spawn(0,K::Wall,{-41,6});
    auto id=g->spawn(0,K::Hauler,{-30,5});g->find(id)->anchored=true;
    g->houses.front().side=0;g->houses.front().fieldFort=true;g->houses.front().expires=300;
    for(auto& r:g->relays)r.side=0;
    destroy(*g,g->first(0,K::MCV)->id);g->tick();
    require(g->winner<0,"power plant remains");
    require(g->sell(plant),"sell last plant");g->tick();
    require(g->winner==1,"wall, fort, beacon and captured facilities cannot sustain the player");
}
void simultaneous(){
    auto g=duel();
    for(int s:{0,1})destroy(*g,g->first(s,K::MCV)->id);
    g->tick();require(g->winner==2,"simultaneous elimination must not award either team a win");
}
void rebuild(){
    for(int level=0;level<=3;level++){
        auto g=std::make_unique<Game>(level,true);
        g->begin();
        auto id=g->first(1,K::MCV)->id;
        g->spawn(1,K::Factory,{43,-10});
        g->spawn(1,K::Plant,{39,-22});
        destroy(*g,id);
        int initial=g->sides[1].cash;
        for(int i=0;i<20*48&&g->winner<0&&!g->built(1,K::Base);++i)g->tick();
        require(g->built(1,K::Base),"a solvent factory should rebuild and deploy a lost HQ");
        require(g->sides[1].cash<=initial-rule(K::MCV).cost,"AI must pay for the replacement vehicle");
    }
}
void lastStand(){
    for(int level=0;level<=3;level++){
        auto g=std::make_unique<Game>(level,true);
        g->entities.clear();
        g->spawn(0,K::Plant,{-36,11});
        g->spawn(1,K::Barracks,{37,-12});
        g->spawn(1,K::Plant,{45,-20});
        g->refresh();g->visibility();g->begin();
        for(int i=0;i<20*165&&g->winner<0;i++)g->tick();
        require(g->sides[1].spent>0&&g->count(1,K::Rocket)>0,"train even after the last command yard falls");
        require(g->winner==1,"a force without an HQ should still be able to attack and win");
    }
}
void lostContact(){
    // The only remaining blue site is on the opposite flank, outside vision.
    // Red has lost its HQ. The surviving army must go and find this site.
    for(int level:{0,1,2,3}){
        auto g=std::make_unique<Game>(level,true);
        g->entities.clear();g->sides[1].cash=0;
        g->spawn(0,K::Plant,{-42,-21});
        g->spawn(1,K::Barracks,{37,-12});
        for(int z=0;z<7;z++)g->spawn(1,K::Rocket,{25,-10.f+2*z});
        g->spawn(1,K::Scout,{25,6});
        g->refresh();g->visibility();g->begin();
        require(!g->canSee(1,{-42,-21}),"test requires fog");
        for(int i=0;i<20*240&&g->winner<0;i++)g->tick();
        require(g->winner==1,"recon should discover and clear a hidden flank structure");
    }
}
void dispersedProduction(){
    for(int level:{2,3}){
        auto g=std::make_unique<Game>(level,true,false,false,true);
        g->entities.clear();g->begin();
        g->spawn(0,K::Base,g->arena.bases[0]);
        auto original=g->spawn(1,K::Base,g->arena.bases[1]);
        g->spawn(1,K::Factory,{160,-8});g->spawn(1,K::Plant,{181,-36});
        g->spawn(1,K::Barracks,{160,-28});
        for(int i:{1,3})g->spawn(1,K::Refinery,g->arena.mines[i].pad);
        g->sides[1].cash=15000;
        g->frame=20*400;g->clock=400;
        g->refresh();g->visibility();
        for(int i=0;i<20*84&&g->count(1,K::Base)<2;i++)g->tick();
        require(g->count(1,K::Base)==2,"advanced commanders should spread a second yard when ahead on resources");
        for(auto& v:g->entities)if(v.side&&v.alive&&v.kind==K::Base&&v.id!=original)
            require(dist(v.p,g->arena.bases[1])>24.f,"production must not be in a single strike radius");
    }
}
void leaveTrack(){
    for(int level:{2,3}){
        auto g=std::make_unique<Game>(level,true);
        g->entities.clear();g->begin();g->noExhibition=true;
        auto rig=g->spawn(0,K::MCV,{8,-10});
        g->spawn(1,K::Base,g->arena.bases[1]);
        g->sides[1].cash=0;
        Group picket;
        for(int i=0;i<4;i++)picket.push_back(g->spawn(1,K::Rifle,{15.f+1.7f*i,-10}));
        g->frame=1500;g->clock=75;g->refresh();g->visibility();
        require(g->give(Group{rig},{Act::Move,{27,-10}})>0,"MCV charge path unavailable");
        int moved=0;
        for(int i=0;i<120;i++){
            g->tick();
            int dodging=0;
            for(Id id:picket)if(auto* u=g->find(id);u&&std::abs(u->p.z+10)>1.6f)dodging++;
            moved=std::max(moved,dodging);
        }
        require(moved>=2&&g->sides[0].crushed<3,"veteran infantry should disperse from an approaching MCV");
    }
}
void reactionClock(){
    for(int level:{1,2,3}){
        auto g=std::make_unique<Game>(level,true);
        g->entities.clear();g->begin();g->noExhibition=true;
        auto target=g->spawn(0,K::Engineer,{20,-10});
        g->spawn(1,K::Refinery,{29,-10});
        auto guard=g->spawn(1,K::Rifle,{24,-10});
        g->frame=1;g->clock=timeStep;g->brain.next=100;
        g->refresh();g->visibility();
        auto cell=World::id(g->find(target)->p);
        g->opponentFog[cell]=0;
        g->bot();
        require(g->find(guard)->order.type==Act::Idle,"no response through fog");
        g->opponentFog[cell]=2;
        const int ticks=level==3?2:level==2?4:8;
        require(responseTicks(level)==ticks,"unexpected local reaction interval");
        for(int step=1;step<=ticks;step++){
            g->frame++;g->clock=g->frame*timeStep;g->bot();
            if(step<ticks)require(!g->find(guard)->order.target,"responded too early");
        }
        require(g->find(guard)->order.target==target,"missed engineer at refinery");
        require(g->brain.next==100,"local response advanced strategic clock");
        g->classicPace=true;g->find(guard)->order={};g->find(guard)->target=0;
        g->frame+=ticks;g->clock=g->frame*timeStep;g->bot();
        require(!g->find(guard)->order.target,"previous replay used accelerated clock");
    }
}
void rollingDefence(){
    auto g=std::make_unique<Game>(3,true);
    g->entities.clear();g->begin();g->noExhibition=true;
    g->spawn(0,K::Base,g->arena.bases[0]);
    g->spawn(1,K::Base,g->arena.bases[1]);
    g->spawn(1,K::Plant,{48,-10});
    g->spawn(1,K::Factory,{36,-22});
    g->sides[1].cash=0;
    for(int i=0;i<7;i++)g->spawn(0,K::Rifle,{28.f-1.3f*(i%3),-11.f+1.2f*(i/3)});
    g->frame=1500;g->clock=75;g->refresh();g->visibility();
    for(int i=0;i<20*50;i++)g->tick();
    require(g->sides[1].crushed>=2,"a desperate commander should roll through a nearby infantry rush");
    require(g->built(1,K::Base),"the MCV should redeploy after defeating the raid");
}
}
int main(){
    try{
        barracksSurvive();protectPermanentSites();mobileCommand();auxiliarySites();simultaneous();rebuild();lastStand();lostContact();dispersedProduction();rollingDefence();leaveTrack();reactionClock();
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
    std::cout<<"Elimination conditions verified\n";
}
