#include "game.hpp"
#include <memory>
#include <stdexcept>
#include <iostream>
using namespace forge;
namespace {
int checks=0;
void check(bool ok,const char* message){
    if(!ok)throw std::runtime_error(message);
    ++checks;
}
void advance(Game& g,int frames){
    for(int i=0;i<frames&&g.winner<0;++i){g.tick();g.sounds.clear();}
}
std::unique_ptr<Game> blank(){
    auto g=std::make_unique<Game>(-1,false,false,false,true);
    g->entities.clear();
    g->spawn(0,K::Base,g->arena.bases[0]);g->spawn(1,K::Base,g->arena.bases[1]);
    g->refresh();g->begin();return g;
}
void maps(){
    const auto& bay=battlefield();const auto& a=battlefield(true);
    check(a.halfX==300&&a.halfZ==208&&a.islands.size()==6&&a.mines.size()==15&&a.stations.size()==7,"incorrect map");
    check(bay.halfX==82&&bay.mines.size()==7,"small map lost");
    check(a.spanX()*a.spanZ()>bay.spanX()*bay.spanZ()*3,"too small");
    for(bool large:{false,true}){
        for(int launch=0;launch<3;launch++){
            auto mem=std::make_unique<Game>(-1,true,false,launch>0,large,launch==2);
            auto& g=*mem;
            auto& m=g.arena;
            for(const auto& e:g.entities)if(!flying(e.kind)){
                if(building(e.kind)){
                    auto why=g.site(e.side,e.kind,e.p,e.id);
                    if(!why.empty())std::cerr<<"site issue "<<ix(e.kind)<<" at "<<e.p.x<<","<<e.p.z<<"\n";
                    check(why.empty(),"invalid structure footprint in this opening");
                }else check(g.map(e.kind).pass(e.p),"unit on blocked tile");
            }
            for(int s=0;s<2;s++){
                check(g.sides[s].online(),"starting power");
                if(launch==0){
                    check(g.use(g.first(s,K::MCV)->id),"first deployment blocked");
                }else{
                    check(g.technology(s)==3,"prebuilt missing research");
                    check(g.count(s,K::Carrier)==(launch==2),"starting carrier count");
                    check(g.count(s,K::Tender)==(launch==2),"starting tender count");
                }
            }
            if(launch==0){
                advance(g,65);
                for(int s=0;s<2;++s){
                    check(g.first(s,K::Base)&&g.shipyardSite(s)!=World::invalid,"large port unavailable");
                    auto route=g.grid.route(m.home(s,P{-24,8}*(s?-1.f:1.f)),m.bases[1-s]);
                    check(!route.empty()&&close(route.back(),m.bases[1-s],9),"no cross-map ground path");
                }
            }
            if(launch!=2)continue;
            std::cout<<"opening "<<m.spanX()<<"x"<<m.spanZ()<<" population "<<g.sides[0].pop
                <<" power "<<g.sides[0].used<<"/"<<g.sides[0].power<<"\n";
            for(P goal:m.stations)for(int s=0;s<2;s++){
                auto path=m.shore(goal)<0?g.water.route(g.first(s,K::Carrier)->p,goal):
                    g.littoral.route(g.first(s,K::Hauler)->p,goal);
                check(!path.empty()&&close(path.back(),goal,7),"no station route");
            }
            for(auto& mineral:m.mines){
                check(std::abs(m.shore(mineral.p))>mineral.r,"ore crossing shoreline");
                auto path=g.littoral.route(g.first(0,K::Hauler)->p,mineral.p);
                check(!path.empty()&&close(path.back(),mineral.p,mineral.r+3),"isolated deposit");
            }
            Group navy;
            for(auto k:fleet)if(!transport(k)){
                auto* hull=g.first(0,k);check(hull!=nullptr,"starting ship missing");navy.push_back(hull->id);
            }
            check(navy.size()==6&&g.give(navy,{Act::Move,m.stations[0]})==6,"fleet did not depart");
            auto builder=g.spawn(0,K::Engineer,m.home(0,{-27,7}));
            check(g.use(builder,m.stations[0]),"station capture task");
            for(int i=0;i<(large?3100:1400);++i){
                advance(g,1);for(auto id:navy){
                    auto* hull=g.find(id);
                    if(!hull||!g.water.pass(hull->p))throw std::runtime_error("warship grounded");
                }
            }
            for(auto id:navy)check(close(g.find(id)->p,m.stations[0],13),"fleet did not arrive");
            check(g.controlled(0)>0,"station not secured");
        }
    }
}
void research(){
    auto mem=blank();auto& g=*mem;
    g.sides[0].cash=50000;
    Id barracks=g.spawn(0,K::Barracks,{-80,20}),factory=g.spawn(0,K::Factory,{-60,20});
    Id yard=g.spawn(0,K::Shipyard,g.arena.ports[0]),strip=g.spawn(0,K::Airfield,{-50,10});
    (void)barracks;(void)yard;(void)strip;
    g.refresh();
    check(!g.train(0,K::Academy),"research without refinery");
    g.spawn(0,K::Refinery,{-86,-1});g.refresh();
    auto* base=g.first(0,K::Base);int cash=g.sides[0].cash;
    check(!g.train(0,K::Gun)&&!g.train(0,K::Sub)&&!g.train(0,K::Siege)&&!g.train(0,K::Orbital),"advanced order before tech");
    check(g.sides[0].cash==cash,"failed order consumed resources");
    Id academy=g.spawn(0,K::Academy,{-70,12});g.find(academy)->deploy=1;g.refresh();
    check(!g.train(0,K::Marksman),"unbuilt academy provided a license");
    advance(g,21);check(g.technology(0)==2,"tier 2");
    check(g.train(0,K::Marksman)&&g.train(0,K::Mechanic)&&g.train(0,K::Sentinel)&&g.train(0,K::Sub),"tier 2 not enabled");
    check(!g.train(0,K::Carrier)&&!g.train(0,K::Barrage)&&!g.train(0,K::Orbital)&&!g.train(0,K::Bomber),"lab bypass");
    Id lab=g.spawn(0,K::Lab,{-68,5});g.refresh();check(g.technology(0)==3,"tier 3");
    check(g.train(0,K::Siege)&&g.train(0,K::Barrage)&&g.train(0,K::Carrier)&&g.train(0,K::Orbital)&&g.train(0,K::Bomber),"tier 3 order failed");
    check(!g.requirement(0,K::Orbital).empty(),"duplicate superweapon");
    advance(g,20);
    int before=g.sides[0].cash;
    float progress=g.find(factory)->queue[0].fraction;
    g.hit(lab,0,1,Hit::Bomb,9000);g.refresh();
    int expected=0;
    for(K k:{K::Siege,K::Barrage,K::Carrier,K::Orbital,K::Bomber})expected+=rule(k).cost;
    check(g.sides[0].cash==before+expected,"incorrect tech refund");
    check(base->queue.empty()&&g.find(factory)->queue.size()==1&&g.find(factory)->queue[0].fraction==progress,"unrelated job changed");
    check(g.technology(0)==2&&g.sides[0].reserved==4,"reserved pop leak");
    g.spawn(0,K::Lab,{-68,5});g.refresh();
    check(g.train(0,K::Carrier),"lab rebuild failed");
    check(g.sell(academy)&&g.technology(0)==1&&g.sides[0].reserved==0,"tech loss did not cascade");
    check(!g.train(0,K::Siege)&&!g.train(0,K::Gun)&&g.train(0,K::Tank),"missing academy bypass");
    check(g.technology(1)==1,"other side was granted research");
}
void supers(){
    auto mem=blank();auto& g=*mem;
    Id lab=g.spawn(0,K::Lab,{-44,-1});
    g.spawn(0,K::Academy,{-55,8});
    Id gun=g.spawn(0,K::Orbital,{-39,-15});
    Id pulse=g.spawn(0,K::Pulse,{-26,-20});
    P p{37,16};
    auto* beam=g.find(gun);
    g.refresh();
    check(!g.sides[0].online()&&beam->cooldown==150,"bad charge initialization");
    advance(g,30);check(beam->cooldown==150&&!g.use(gun,p),"charged without power");
    for(int j=0;j<4;j++)g.spawn(0,K::Plant,{-40.f+j*7,29});
    g.refresh();
    check(g.powered(*beam)&&!g.use(gun,p),"instant charge");
    advance(g,450);
    check(beam->cooldown<128&&beam->cooldown>127,"charge rate");
    float saved=beam->cooldown;
    check(g.sell(lab),"laboratory sell");
    advance(g,200);check(beam->cooldown==saved,"charged without lab");
    lab=g.spawn(0,K::Lab,{-44,-1});g.refresh();
    advance(g,2550);
    check(!beam->cooldown&&g.find(pulse)->cooldown==0,"weapon did not finish charge");
    check(!g.use(gun,{320,307})&&!g.use(pulse),"out of bounds");
    check(g.use(gun,p)&&!g.use(gun,p),"launch failed or duplicated");
    advance(g,40);g.sell(lab);advance(g,1);
    check(g.missions.empty()&&beam->cooldown==75,"lost tech did not interrupt launch");
    g.spawn(0,K::Lab,{-44,-1});g.refresh();advance(g,1501);
    Id tower=g.spawn(1,K::Factory,p);
    Id soldier=g.spawn(1,K::Rifle,p+P{7,0});
    Id victim=g.spawn(1,K::Tank,p+P{12,0});
    Id interceptor=g.spawn(1,K::Interceptor,p);
    Id friendUnit=g.spawn(0,K::Plant,p+P{0,7});
    Id safe=g.spawn(1,K::Tank,p+P{31,0});
    g.refresh();
    check(g.use(pulse,p),"pulse target");
    advance(g,79);
    check(!g.find(victim)->silenced(),"premature EMP");
    advance(g,2);
    check(g.find(victim)->silenced()&&g.find(tower)->silenced()&&g.find(interceptor)->silenced(),"missed vehicles or production");
    check(!g.find(soldier)->silenced()&&!g.find(friendUnit)->silenced()&&!g.find(safe)->silenced(),"EMP hit wrong targets");
    check(g.train(1,K::Tank),"production order not stored during blackout");
    auto startAir=g.find(interceptor)->p;
    g.give(Group{interceptor},{Act::Move,startAir+P{-13,0}});
    advance(g,1);
    float step=dist(startAir,g.find(interceptor)->p);
    check(step>0&&step<=g.speedOf(*g.find(interceptor))*timeStep*.581f,"pulse did not slow aircraft");
    advance(g,50);check(g.find(tower)->queue[0].fraction==0,"production during EMP");
    advance(g,250);check(g.find(tower)->queue[0].fraction>0,"production did not resume");
    float hp=g.find(tower)->hp;
    check(g.use(gun,p),"orbital target");
    advance(g,119);check(g.find(tower)->hp==hp,"premature beam hit");
    auto ally=g.spawn(0,K::Mechanic,p+P{0,-4});
    advance(g,2);
    check(g.find(tower)&&g.find(tower)->hp==hp-2100&&!g.find(soldier),"orbital damage");
    check(g.find(interceptor)->ratio()==1&&g.find(safe)->ratio()==1,"beam hit wrong layer");
    check(g.find(ally)&&g.find(ally)->ratio()==1,"friendly fire");
    check(g.launches[0]==3&&g.missions.empty(),"strike accounting");
}
void interrupt(){
    for(int route=0;route<5;++route){
        auto mem=std::make_unique<Game>(-1,true,false,true,true,true);
        auto& g=*mem;
        auto* gun=g.first(1,K::Orbital);
        auto* defender=g.first(0,K::Base);
        auto target=defender->p;
        auto* laboratory=g.first(1,K::Lab);
        const float hp=defender->hp;
        check(gun&&g.powered(*gun)&&g.shown(*gun),"gun is not public");
        check(!g.shown(*laboratory),"telegraph leaks tech locations");
        check(g.use(gun->id,target),"enemy cannot launch");
        advance(g,46);
        if(route==0){
            g.hit(g.first(1,K::Plant)->id,0,0,Hit::Bomb,5000);
        }else if(route==1){
            g.hit(laboratory->id,0,0,Hit::Bomb,5000);
        }else if(route==2){
            auto* jammer=g.first(0,K::Seeker);
            jammer->p=gun->p+P{1,0};
            check(g.use(jammer->id)&&gun->silenced(),"seeker EMP did not reach guided weapon");
        }else if(route==3){
            g.hit(gun->id,0,0,Hit::Bomb,5000);
        }else{
            g.hit(g.first(1,K::Academy)->id,0,0,Hit::Bomb,5000);
        }
        advance(g,1);
        check(g.missions.empty()&&(!gun->alive||gun->cooldown==75),"channel did not break");
        advance(g,86);
        check(defender->hp==hp,"interrupted orbital still hit the base");
        if(route==0)check(!g.sides[1].online()&&gun->cooldown==75,"power loss countdown");
        if(route==4)check(g.technology(1)==1&&g.first(1,K::Siege)!=nullptr,"removed an existing tank on losing T3");
    }
    auto mem=blank();auto& g=*mem;
    auto ship=g.spawn(1,K::Sub,{-38,-72});
    auto observer=g.spawn(0,K::Sentinel,{-35,-1});
    check(g.use(observer,g.find(ship)->p)&&!g.shown(*g.find(ship)),"radar replaced sonar");
    auto jammer=g.spawn(0,K::Seeker,{-40,-72});
    g.find(ship)->disarmed=11;
    check(g.use(jammer)&&g.find(ship)->disarmed==11,"EMP shortened a previous shutdown");
}
void units(){
    auto mem=blank();auto& g=*mem;
    auto service=g.spawn(0,K::Mechanic,{-70,18});
    auto a=g.spawn(0,K::Siege,{-73,20}),b=g.spawn(0,K::Scout,{-69,21}),c=g.spawn(0,K::Tank,{-68,16});
    for(auto id:{a,b,c})g.find(id)->hp-=115;
    advance(g,10);
    check(g.find(b)->hp==rule(K::Scout).hp-107&&g.find(a)->hp==rule(K::Siege).hp-115,"single repair choice");
    check(g.use(service),"activate support");
    advance(g,10);
    check(g.find(b)->hp==rule(K::Scout).hp-91&&g.find(a)->hp==rule(K::Siege).hp-99&&g.find(c)->hp==rule(K::Tank).hp-99,"group repair");
    auto tender=g.spawn(0,K::Tender,{-5,-76}),hull=g.spawn(0,K::Carrier,{-10,-76});
    g.find(hull)->hp-=160;
    advance(g,10);check(g.find(tender)&&g.find(hull)->hp==rule(K::Carrier).hp-150,"tender failed");
    auto scout=g.spawn(0,K::Sentinel,{-33,-22});
    g.mist=true;g.visibility();
    auto* enemy=g.first(1,K::Base);check(!g.shown(*enemy),"premature sight");
    check(g.use(scout,enemy->p)&&g.shown(*enemy)&&enemy->marked>0,"remote scan unavailable");
    advance(g,210);check(!g.shown(*enemy)&&!g.use(scout,enemy->p),"scan did not expire");
    Id target=g.spawn(1,K::Tank,g.find(a)->p+P{8,0});
    check(g.find(a)->canCrush(*g.find(target)),"heavy crush");
    g.visibility();g.give(Group{a},{Act::Attack,g.find(target)->p,target});
    int rounds=0;
    for(int i=0;i<18&&!rounds;i++){
        advance(g,1);
        for(auto& shot:g.shots)if(shot.from==a&&shot.victim==target&&shot.ammo==Hit::Cannon)rounds++;
    }
    check(rounds==2,"both barrels did not fire");
    check(g.use(a)&&g.find(a)->incoming(Hit::Cannon,100)<60,"reactive shield");
    auto gun=g.spawn(0,K::Barrage,{-51,3});check(g.use(gun,{-31,5}),"no rocket area command");
    int rockets=0;
    for(int i=0;i<42;i++){
        advance(g,1);
        for(auto& shot:g.shots)if(shot.time==g.clock&&shot.from==gun&&shot.ammo==Hit::Salvo)++rockets;
    }
    check(rockets==6&&g.find(gun)->burst==0&&g.find(gun)->cooldown>0,"incomplete rocket salvo");
}
void specialists(){
    auto mem=blank();auto& g=*mem;
    auto sniper=g.spawn(0,K::Marksman,{-37,16});
    auto target=g.spawn(1,K::Rocket,{-18,16});
    auto tank=g.spawn(1,K::Tank,{-24,13});
    check(!g.eligible(*g.find(sniper),*g.find(tank)),"sniper can attack heavy armor");
    check(g.find(sniper)->range()==15&&g.use(sniper)&&g.find(sniper)->range()==20,"sniper skill");
    advance(g,15);check(!g.find(target),"long range marksman");
    auto plane=g.spawn(0,K::Mariner,{10,-78});
    auto enemy=g.spawn(1,K::Carrier,{20,-78});
    auto sub=g.spawn(1,K::Sub,{16,-76});
    check(!g.eligible(*g.find(plane),*g.find(sub))&&!g.eligible(*g.find(plane),*g.find(tank)),"torpedo target restriction");
    check(g.use(plane)&&g.give(Group{plane},{Act::Attack,g.find(enemy)->p,enemy})==1,"mariner sortie");
    advance(g,23);
    check(g.find(enemy)->ratio()==1&&g.intercepted[1]==1&&!g.find(enemy)->disarmed,"deck should intercept the first torpedo");
    check(g.find(plane)->shot<.75f&&g.find(plane)->shot>0,"torpedo speed buff");
    advance(g,30);
    check(g.find(enemy)->hp==rule(K::Carrier).hp-g.find(plane)->directHit(*g.find(enemy))&&g.find(enemy)->disarmed>0,
          "second air dropped torpedo should penetrate and silence the carrier during the deck cooldown");
    check(seatCost(K::Lander,K::Siege)==6&&seatCost(K::Lift,K::Siege)==0,"base transport capacity");
}
void droneTest(){
    for(int airCover:{0,1}){
        auto mem=blank();auto& g=*mem;
        Id carrier=g.spawn(0,K::Carrier,{-25,-68});
        Id port=g.spawn(1,K::Shipyard,{-1,-68});
        if(airCover)g.spawn(1,K::Cutter,{-10,-65});
        g.refresh();advance(g,72);
        if(airCover)check(g.intercepted[1]>0&&g.find(port)->ratio()==1,"drone was not intercepted");
        else check(g.find(port)->ratio()<1,"drone failed against undefended port");
        check(g.use(carrier,{-1,-68}),"carrier special");
        advance(g,130);
        check(!g.find(port)||g.find(port)->ratio()<1,"single gun stopped all four aircraft");
    }
}
}
int main(){
    std::cout.setf(std::ios::unitbuf);
    try{maps();research();supers();interrupt();units();specialists();droneTest();
        std::cout<<"strategic checks "<<checks<<" OK\n";
    }catch(std::exception& ex){std::cerr<<"FAIL "<<ex.what()<<"\n";return 1;}
}
