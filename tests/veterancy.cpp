#include "save.hpp"
#include <iostream>
#include <stdexcept>
using namespace forge;
namespace {
void check(bool ok,const char* reason){if(!ok)throw std::runtime_error(reason);}
void lastHitOnly(){
    Game g(-1,false);
    auto& support=*g.first(0,K::Rifle);
    auto& finisher=*g.first(0,K::Rocket);
    Id enemy=g.first(1,K::Tank)->id;
    g.hit(enemy,support.id,0,Hit::Cannon,770);
    check(g.find(enemy)&&g.find(enemy)->hp<450,"setup requires a damaged but living tank");
    check(support.stars()==0,"nonlethal damage awarded rank");
    g.hit(enemy,finisher.id,0,Hit::Cannon,800);
    check(!g.find(enemy)&&support.stars()==0&&finisher.stars()==1,"only the rocket that finished the tank should gain a star");
    g.hit(enemy,support.id,0,Hit::Cannon,30000);
    check(support.killValue==0&&finisher.killValue==870,"duplicate kill or partial credit");
}
void thresholds(){
    Game g(-1,false);
    auto& r=*g.first(0,K::Rifle);
    auto kill=[&](K kind){g.hit(g.spawn(1,kind,{0,10}),r.id,0,Hit::HE,20000);};
    kill(K::Rifle);kill(K::Rifle);
    check(r.killValue==240&&r.stars()==0,"exactly twice the cost must not promote");
    kill(K::Rifle);
    check(r.killValue==360&&r.stars()==1,"third same-cost finish should be one star");
    kill(K::Rifle);
    check(r.killValue==480&&r.stars()==2,"fourth finish should be two stars");
    kill(K::Rifle);
    check(r.killValue==600&&r.stars()==3,"exactly five times the cost must be three stars");
    kill(K::Plant);
    check(r.killValue==1040&&r.stars()==3,"value must still accumulate at the cap");
    int promotions=0;
    for(auto& f:g.effects)if(f.kind==Fx::Promotion)check(f.value==++promotions,"rank notification order");
    check(promotions==3,"wrong number of rank notifications");
    auto& second=*g.find(g.spawn(1,K::Rifle,{14,8}));
    for(K k:{K::Skyguard,K::Rifle})g.hit(g.spawn(0,k,{5,1}),second.id,1,Hit::HE,20000);
    check(second.killValue==420&&second.stars()==2,"exactly 3.5x or opponent promotion");
    auto& tank=*g.first(0,K::Tank);
    g.hit(g.spawn(1,K::Tank,{18,7}),tank.id,0,Hit::Cannon,20000);
    check(tank.killValue==870&&!tank.stars(),"cheap and expensive units must have different thresholds");
    g.hit(g.first(1,K::MCV)->id,second.id,0,Hit::Cannon,30000);
    check(second.killValue==420,"wrong team credited");
    Entity odd;odd.kind=K::Interceptor;odd.killValue=3132;
    check(odd.stars()==1,"fractional threshold rounded down");++odd.killValue;
    check(odd.stars()==2,"fractional threshold did not round up");
}
void specialCases(){
    Game g(-1,false);
    auto& r=*g.first(0,K::Rifle);
    auto& cart=*g.find(g.spawn(0,K::Hauler,{1,2}));
    g.hit(g.spawn(1,K::Rifle,{1,2}),cart.id,0,Hit::Crush,20000);
    check(cart.killValue==120,"crushing did not count");
    auto& drop=*g.find(g.spawn(1,K::Rocket,{4,0}));
    drop.reinforcement=true;
    for(int side:{0,1})g.spawn(side,K::Rifle,{4,0});
    g.spawn(1,K::Plant,{4,0});
    g.damageArea(r.id,0,{4,0},Hit::HE,20000,1.5f);
    check(r.killValue==560&&!drop.alive,"splash must count each paid enemy once, not allies or free reinforcements");
    g.hit(g.houses.front().id,r.id,0,Hit::HE,20000);
    g.hit(g.relays.front().id,r.id,0,Hit::HE,20000);
    check(r.killValue==560,"neutral buildings awarded credit");
    g.hit(g.spawn(1,K::Tank,{9,7}),0,0,Hit::Cannon,20000);
    check(r.killValue==560,"anonymous support strike credited an unrelated unit");
    auto& turret=*g.find(g.spawn(0,K::Turret,{1,1}));
    g.hit(g.spawn(1,K::Factory,{8,3}),turret.id,0,Hit::HE,20000);
    check(!turret.killValue&&!turret.stars(),"buildings should not gain ranks");
    auto& plane=*g.find(g.spawn(0,K::Interceptor,{5,4}));
    auto& lift=*g.find(g.spawn(1,K::Lift,{5,6}));
    auto& troop=*g.first(1,K::Rocket);
    troop.alive=false;troop.carrier=lift.id;lift.passengers.push_back(troop.id);
    g.hit(lift.id,plane.id,0,Hit::Missile,20000);
    check(!troop.alive&&troop.carrier==0&&plane.killValue==1230,"lost transport cargo missing from value");
    auto& h=g.houses.back();
    auto& guard=*g.first(1,K::Rifle);
    h.side=1;h.passengers.push_back(guard.id);guard.alive=false;guard.carrier=h.id;
    g.hit(g.spawn(0,K::Tank,{9,9}),guard.id,1,Hit::Cannon,20000);
    check(guard.killValue==870&&guard.stars()==3,"garrisoned shooter lost credit");
    g.hit(h.id,r.id,0,Hit::HE,20000);
    check(guard.alive&&guard.stars()==3&&r.killValue==560,"evacuated troops must not count as kills");
}
void resumeValue(){
    Game g(-1,true,false,false,false,false,false,Faction::Gale,Faction::Seawall);
    auto& r=*g.first(0,K::Rifle);
    g.hit(g.first(1,K::Rocket)->id,r.id,0,Hit::HE,20000);
    g.refresh();
    auto copy=unpackSave(packSave(g,{}));
    check(copy.game!=nullptr,"new save invalid");
    auto& h=*copy.game;
    auto& restored=*h.find(r.id);
    check(restored.killValue==270&&restored.stars()==1,"kill value not restored");
    h.hit(h.first(1,K::Rocket)->id,r.id,0,Hit::HE,20000);
    check(restored.killValue==540&&restored.stars()==2,"rank after load");
}
void oldSave(const char* path){
    auto copy=readSave(path);
    check(copy.game!=nullptr,"legacy save invalid");
    auto& g=*copy.game;
    check(g.first(0,K::Rifle)->killValue==0,"old chip damage must not transfer");
    check(g.first(0,K::Tank)->stars()==1&&g.first(0,K::Scout)->stars()==2&&g.first(0,K::Rocket)->stars()==3,"legacy ranks lost");
}
}
int main(int argc,char** argv)try{
    lastHitOnly();thresholds();specialCases();resumeValue();
    if(argc>1)oldSave(argv[1]);
    std::cout<<"Last-hit promotion checks passed.\n";
    return 0;
}catch(const std::exception& ex){std::cerr<<ex.what()<<"\n";return 1;}
