#include "campaign.hpp"
#include "save.hpp"
#include "pvp/wire.hpp"
#include <iostream>
#include <stdexcept>

using namespace forge;
namespace {
void requireTest(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
void advance(Campaign& script,Game& g,int ticks){
    while(ticks-->0&&g.winner<0){g.tick();script.step(g);g.sounds.clear();}
}
void legacy(){
    auto clean=[](const Game& g){
        for(auto& e:g.entities)requireTest(e.feature==Special::None,"campaign aircraft in skirmish");
        for(auto& h:g.houses)requireTest(h.feature==Special::None&&h.garrisonable(),"campaign objective in skirmish");
    };
    for(bool large:{false,true}){
        clean(Game(1,true,false,false,large));
        clean(Game(3,true,false,true,large));
        clean(Game(2,true,false,false,large,true));
        clean(Game(2,true,false,false,large,false,true));
        clean(Game(3,true,false,false,large,false,false,Faction::Gale,Faction::Seawall,false,true));
        clean(Game(3,true,false,false,large,false,false,Faction::Seawall,Faction::Gale,false,false,true));
        clean(Game(-1,false,true));
        pvp::Settings room;room.large=large;
        clean(*room.make(Faction::Seawall,Faction::Gale));
    }
    requireTest(rule(K::Lift).factory==K::Airfield&&rule(K::Lift).hp==770,"ordinary lift stats changed");
    requireTest(courierRule.factory==K::None&&drumRule.factory==K::None,"mission props must not be purchasable");
}
void oil(){
    Campaign c(Chapter::Hold);auto game=c.make();auto& g=*game;
    auto drum=std::find_if(g.houses.begin(),g.houses.end(),[](auto& h){return h.drum();});
    requireTest(drum!=g.houses.end(),"place fuel drums in the mission");
    auto chain=Campaign::blastChain(g,*drum);
    requireTest(chain.size()==2&&chain.front()==&*drum,"blast prediction should include only linked drums");
    auto p=drum->p;
    auto first=drum->id;
    auto n=g.spawn(0,K::Rifle,p+P{0,2});
    auto far=g.spawn(0,K::Rifle,p+P{0,11});
    auto foe=g.spawn(1,K::Rifle,p+P{0,-2});
    auto air=g.spawn(1,K::Gunship,p);
    auto armor=g.spawn(1,K::Tank,p+P{0,3});
    requireTest(g.houseSeats(*drum)==0&&!g.give(Group{n},{Act::Garrison,p,first}),"barrels cannot be entered");
    requireTest(g.give(Group{n},{Act::Attack,p,first})==1,"normal click attack must allow neutral fuel");
    g.hit(first,n,0,Hit::Rifle,18);
    requireTest(g.find(first)&&drum->ratio()<1,"nonlethal hits should not detonate fuel");
    g.hit(first,n,0,Hit::Cannon,300);
    requireTest(!g.find(first)&&c.burned(g)>=2,"nearby oil drums must chain exactly once");
    requireTest(!g.find(foe)&&!g.find(n),"blast must harm both teams");
    requireTest(g.find(armor)&&g.find(armor)->ratio()<1,"heavy armor should take reduced damage");
    requireTest(g.find(far)&&g.find(far)->ratio()==1&&g.find(air)&&g.find(air)->ratio()==1,"blast bounds or layer");
    auto health=g.find(armor)->hp;
    g.hit(first,n,0,Hit::Cannon,300);
    requireTest(health==g.find(armor)->hp,"destroyed barrel emitted twice");
    g.refresh();requireTest(g.grid.pass(p),"oil debris blocks pathfinding");
}
void buildings(){
    for(auto style:{Special::Customs,Special::Warehouse,Special::Terminal}){
        Campaign c(Chapter::Hold);auto game=c.make();auto& g=*game;
        auto h=std::find_if(g.houses.begin(),g.houses.end(),[&](auto& b){return b.feature==style;});
        requireTest(h!=g.houses.end()&&h->side==-1&&h->garrisonable(),"missing neutral port building");
        requireTest(h->maxHealth()==houseRule.hp&&h->spec().armor==houseRule.armor&&g.houseSeats(*h)==houseCapacity,
                    "new model must keep the same garrison rules");
        Group men;
        for(int i=0;i<7;i++)men.push_back(g.spawn(0,K::Rifle,h->p+aim(i*2*pi/7)*4));
        requireTest(g.give(men,{Act::Garrison,h->p,h->id})==6,"six garrison seats");
        advance(c,g,42);
        requireTest(h->occupied==6&&h->side==0,"troops did not enter");
        requireTest(g.use(h->id)&&h->side==-1&&!h->occupied,"F must evacuate and restore neutral status");
        requireTest(g.give(men,{Act::Garrison,h->p,h->id})==6,"re-enter");
        advance(c,g,56);
        requireTest(h->occupied>0,"re-entry failed");
        auto soldier=h->passengers.front();g.hit(h->id,0,1,Hit::HE,5000);
        requireTest(!h->alive&&g.find(soldier)&&!g.find(soldier)->carrier&&g.find(soldier)->ratio()<1,"collapsed house must release troops");
    }
}
void air(){
    Campaign c(Chapter::Strike);auto game=c.make();auto& g=*game;
    requireTest(!c.request(g,{0,53})&&c.available==Campaign::sorties,"invalid drop must keep the flight");
    requireTest(c.request(g,{-4,16})&&!c.request(g,{6,20}),"one sortie per cooldown");
    auto plane=c.flights.front().plane;
    auto* transport=g.find(plane);
    requireTest(transport&&transport->courier()&&transport->occupied==6&&transport->spec().speed>rule(K::Lift).speed,
                "fast transport missing manifest");
    requireTest(!g.give(Group{plane},{Act::Move,{}})&&!g.use(plane,{-3,4}),"cannot redirect a committed flight");
    auto team=g.military(0);
    requireTest(std::find(team.begin(),team.end(),plane)==team.end(),"F2 should not divert reinforcements");
    int guard=0;
    while(c.chutes.empty()&&guard++<220)advance(c,g,1);
    requireTest(!c.chutes.empty()&&transport->occupied==5,"troops must jump in sequence");
    auto safe=c.chutes.front().soldier;
    auto inside=transport->passengers;
    g.hit(plane,0,1,Hit::Missile,500);
    advance(c,g,75);
    requireTest(!g.find(plane)&&g.find(safe)&&c.landed[0]==1&&c.lost[0]==5,"partial interception must spare jumpers only");
    for(auto id:inside)requireTest(!g.find(id)&&!g.entities[id-1].carrier,"dead passenger retained");
    requireTest(c.chutes.empty()&&c.flights.empty(),"drop cleanup");
    advance(c,g,Campaign::turnaround);
    requireTest(c.request(g,{-6,16}),"second flight");
    advance(c,g,260);
    requireTest(c.landed[0]==7&&c.flights.empty()&&c.chutes.empty(),"complete drop and aircraft exit");
    for(auto id:c.reinforcements)if(auto* u=g.find(id))requireTest(g.grid.pass(u->p)&&!u->carrier&&u->feature==Special::None,"landing on inaccessible terrain");
}
void limits(){
    Campaign c(Chapter::Strike);auto game=c.make();auto& g=*game;
    requireTest(Campaign::blastChain(g,g.houses[3]).size()==3,"tower chain preview");
    auto planeCount=[&]{return std::count_if(g.entities.begin(),g.entities.end(),[](auto& e){return e.courier()&&e.alive;});};
    requireTest(!c.request(g,World::invalid)&&!c.request(g,{-56,2})&&!c.request(g,{0,46}),"no drops at sea or out of bounds");
    auto normal=g.sides[0].pop;
    g.sides[0].reserved=maxUnits-normal-6;
    requireTest(!c.request(g,{-3,19})&&!planeCount()&&c.available==3,"crew and aircraft need seven spare slots");
    g.refresh();
    for(int flight=0;flight<3;flight++){
        requireTest(c.request(g,{-3,19})&&planeCount()==1,"valid flight");
        requireTest(g.sides[0].pop+g.sides[0].reserved==normal+6*flight+7,"boarding population");
        advance(c,g,119);
        requireTest(g.sides[0].reserved>0&&g.sides[0].pop+g.sides[0].reserved==normal+6*flight+7,"parachutes must reserve seats");
        advance(c,g,Campaign::turnaround-120);
        requireTest(!c.request(g,{-3,19}),"premature launch");
        advance(c,g,1);
        requireTest(!planeCount()&&g.sides[0].reserved==0&&g.sides[0].pop==normal+6*(flight+1),"population on exit");
    }
    requireTest(!c.request(g,{-3,19})&&!c.available&&c.landed[0]==18,"no fourth flight");
    requireTest(!writeSave("mission-prohibited.tfs",g,BookMark{},false),"a temporary mission must never become a skirmish save");
}
void intercept(){
    Campaign c(Chapter::Hold);auto game=c.make();auto& g=*game;
    auto at=Campaign::dropSites[0]+P{19,0};
    for(float z:{-3.f,0.f,3.f})g.spawn(0,K::Flak,at+P{0,z});
    advance(c,g,Campaign::preparation+195);
    requireTest(c.intercepted>=1&&c.landed[1]==0&&c.lost[1]==6,"live anti-air must stop a fully loaded transport");
}
}
int main(){
    try{legacy();oil();buildings();air();limits();intercept();}
    catch(const std::exception& e){std::cerr<<"Mission rule failure: "<<e.what()<<'\n';return 1;}
    std::cout<<"Campaign mechanics and isolation passed.\n";
}
