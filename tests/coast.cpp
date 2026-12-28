#include "game.hpp"
#include "driver.hpp"
#include <iostream>
#include <stdexcept>
using namespace forge;

namespace {
void check(bool ok,const char* msg){if(!ok)throw std::runtime_error(msg);}
void step(Game& g,int ticks){while(ticks--){g.tick();g.sounds.clear();}}
void seaLanes(){
    Game g(-1,false,false,false,true);
    auto& map=g.arena;
    check(map.spanX()*map.spanZ()==4*300*208,"playable area is not 4x the 0.7 strait");
    check(map.mines.size()==15&&map.stations.size()==7,"resource count changed");
    int sea=0,islands=0;
    for(const auto& oreSite:map.mines){
        if(map.shore(oreSite.p)<0)++sea;
        else if(std::abs(oreSite.p.z)>120)++islands;
        check(!g.grid.pass(oreSite.p)&&!g.water.pass(oreSite.p),"ore is solid");
        check(dist(oreSite.p,map.bases[0])>=32,"opening economy too close to base");
        auto path=g.map(K::Hauler).route(map.bases[0],oreSite.p);
        check(!path.empty()&&close(path.back(),oreSite.p,oreSite.r+2.f),"unreachable mineral site");
    }
    check(sea==4&&islands==4,"wrong distribution of sea and island minerals");
    auto port=map.ports[0];
    for(K kind:{K::MCV,K::Scout,K::Hauler,K::Mechanic,K::Hero,K::Engineer}){
        auto& nav=g.map(kind);
        check(nav.pass(port)&&nav.pass(map.bases[0]),"amphibious navigation");
        auto way=nav.route(map.bases[0],port);
        check(!way.empty()&&close(way.back(),port,1),"amphibious route from base");
    }
    for(K kind:{K::Rifle,K::Tank,K::Siege,K::Gun})check(!g.map(kind).pass(port),"land unit walking on water");
    check(!g.map(K::Cruiser).pass(map.bases[0]),"warship on land");
    auto* u=g.first(0,K::MCV);
    check(g.give(Group{u->id},{Act::Move,port})==1,"MCV water move rejected");
    step(g,310);
    check(close(u->p,port,1.5f)&&g.use(u->id),"water deployment rejected");
    step(g,65);
    check(u->kind==K::Base&&g.shipyardSite(0)!=World::invalid,"offshore base or dock");
    P waterPlot=port+P{-12,0};
    for(K kind:{K::Barracks,K::Factory,K::Airfield})check(!g.site(0,kind,waterPlot).empty(),"land factory accepted at sea");
    check(!g.site(0,K::Refinery,waterPlot).empty(),"sea refinery must use marked pad");
    for(K kind:{K::Plant,K::Turret,K::Academy,K::Lab,K::Orbital,K::Pulse,K::Sam,K::Depot,K::Shipyard})
        check(g.site(0,kind,waterPlot).empty(),"platform not buildable at sea");
    check(g.use(u->id),"cannot pack floating HQ");
    step(g,65);check(u->kind==K::MCV&&g.map(u->kind).pass(u->p),"packed MCV stranded");
}
void fortifications(){
    Game g(-1,false);
    check(g.use(1),"HQ opening");step(g,65);
    check(g.missing(0,K::Bastion)==K::Academy&&g.missing(0,K::Citadel)==K::Academy,"advanced turret bypass");
    g.spawn(0,K::Academy,{-30,-3});g.refresh();
    check(g.missing(0,K::Bastion)==K::None&&g.missing(0,K::Citadel)==K::Lab&&g.missing(0,K::Bombard)==K::Lab,"T3 gating");
    for(auto f:{Faction::Gale,Faction::Seawall}){
        K prev=K::Turret;
        for(K k:{K::Bastion,K::Citadel}){
            const Rule& r=rule(k,f);const Rule& previous=rule(prev,f);
            check(r.range>previous.range&&r.cost>previous.cost&&r.power<previous.power&&r.hp>previous.hp&&
                  r.baseDamage*(twinGun(k,f)?2:1)/r.interval>previous.baseDamage*(twinGun(prev,f)?2:1)/previous.interval,"defense progression");
            prev=k;
        }
        check(rule(K::Bombard,f).range>rule(K::Citadel,f).range+15&&rule(K::Bombard,f).hp<rule(K::Gun,f).hp,"siege tradeoff");
    }
    check(g.train(0,K::Wall),"wall order");step(g,25);
    auto ids=g.placeWall(1,{-32,18},{-24,18});
    check(ids.size()==5&&g.sides[0].spent==rule(K::Wall).cost*5,"wall drag cost and adjacency");
    check(!g.grid.line({-28,15},{-28,22})&&!g.littoral.line({-28,15},{-28,22}),"wall does not block infantry");
    auto* wall=g.find(ids[2]);
    check(wall&&wall->wallMask==3&&!targets(K::Scout,K::Wall)&&!targets(K::Rifle,K::Wall)&&targets(K::Tank,K::Wall),"wall attack filter");
    g.hit(wall->id,0,1,Hit::Auto,9999);g.hit(wall->id,0,1,Hit::Rifle,9999);
    check(wall->ratio()==1,"bullets damaged wall");
    g.hit(wall->id,0,1,Hit::Cannon,9999);step(g,1);
    check(!g.find(ids[2])&&g.grid.pass({-28,18})&&g.find(ids[1])->wallMask==2,"breach failed");
}
void hangars(){
    Game g(-1,false);
    g.begin();g.sides[0].cash=30000;
    Id field=g.spawn(0,K::Airfield,{-32,-6});g.spawn(0,K::Plant,{-19,-8});
    g.spawn(0,K::Academy,{-11,-6});g.spawn(0,K::Lab,{-13,-18});
    auto& jet=*g.find(g.spawn(0,K::Interceptor,{-26,-5}));
    auto& bait=*g.find(g.spawn(1,K::Lift,{-19,-5}));
    bait.hp=3000;g.refresh();
    check(jet.rounds==4&&jet.hangar==field,"jet slot binding");
    for(K k:{K::Bomber,K::Sentinel,K::Seeker,K::Mariner})check(g.train(0,k,field),"slot reservation");
    check(g.find(field)->slots==hangarSlots&&!g.train(0,K::Interceptor,field)&&g.train(0,K::Gunship,field)&&g.train(0,K::Lift,field),"hangar cap and rotorcraft");
    check(g.cancel(field,1)&&g.find(field)->slots==4,"release cancelled order");
    for(int i=0;i<110&&jet.flight==Flight::Ready;i++)step(g,1);
    check(jet.rounds==0&&jet.servicing(),"interceptor did not spend missiles");
    g.give(Group{jet.id},{Act::Move,{-35,-18}});
    for(int i=0;i<140&&jet.flight!=Flight::Loading;i++)step(g,1);
    check(jet.flight==Flight::Loading,"interceptor did not land");
    g.find(field)->disarmed=1.1f;step(g,20);
    check(jet.resupply==0,"reload through EMP");
    g.find(field)->disarmed=0;step(g,79);
    check(!jet.rounds,"missiles rearmed early");
    step(g,1);check(jet.rounds==4&&jet.flight==Flight::Takeoff,"missile reload time");
    step(g,42);check(jet.flight==Flight::Ready&&jet.order.type==Act::Move,"lost order on reload");
    Id second=g.spawn(0,K::Airfield,{-36,26});g.refresh();
    g.hit(field,0,1,Hit::Orbital,9999);g.refresh();
    check(jet.hangar==second&&g.find(second)->slots>0,"hangar reassignment");
}
void objectives(){
    Game g(-1,false,false,false,true);g.begin();
    auto& station=g.relays.front();
    auto& house=g.houses.front();
    check(!g.water.pass(station.p)&&!g.grid.pass(house.p)&&!g.littoral.pass(station.p),"objective footprints");
    g.spawn(0,K::Lander,station.p+P{6,0});step(g,115);
    check(g.controlled(0)==0,"passive capture by naval presence");
    auto eng=g.spawn(0,K::Engineer,station.p+P{-7,0});
    check(g.give(Group{eng},{Act::Engineer,station.p,station.id})==1,"engineer denied station");
    step(g,68);check(station.side<0,"capture too early");
    step(g,135);
    check(!g.find(eng)&&station.side==0&&g.controlled(0)==1&&g.sides[0].seaIncome>=firstSupply,"occupation/income");
    auto spy=g.spawn(1,K::Engineer,station.p+P{0,-6});
    check(g.use(spy,station.p),"retake command");step(g,113);
    check(station.side==1&&g.controlled(1)==1,"retake");
    auto ship=g.spawn(0,K::Cruiser,station.p+P{-14,0});
    check(g.give(Group{ship},{Act::Attack,station.p,station.id}),"station target");
    step(g,60);check(station.ratio()<1,"guns failed to hit relay");
    g.hit(station.id,ship,0,Hit::Naval,6000);step(g,1);
    auto income=g.sides[1].seaIncome;step(g,215);
    check(!g.find(station.id)&&g.water.pass(station.p)&&g.controlled(1)==0&&income==g.sides[1].seaIncome,"destroyed relay returned");
    Group squad;
    for(int i=0;i<7;i++)squad.push_back(g.spawn(0,K::Rifle,house.p+P{-8,float(i-3)}));
    g.refresh();int pop=g.sides[0].pop;
    check(g.give(squad,{Act::Garrison,house.p,house.id})==6,"garrison capacity");
    step(g,110);
    check(house.passengers.size()==6&&house.side==0&&g.sides[0].pop==pop,"occupants missing");
    Id enemy=g.spawn(1,K::Rifle,house.p+P{9,0});
    step(g,30);check(!g.find(enemy)||g.find(enemy)->ratio()<1,"garrison did not fire");
    check(g.use(house.id)&&house.passengers.empty()&&house.side<0,"cannot evacuate");
    for(auto id:squad)check(g.find(id)&&!g.find(id)->carrier&&g.grid.pass(g.find(id)->p),"lost inhabitant");
    check(g.give(squad,{Act::Garrison,house.p,house.id})==6,"regarrison");
    step(g,75);g.hit(house.id,0,1,Hit::HE,9999);step(g,1);
    check(!g.find(house.id)&&house.passengers.empty()&&g.grid.pass(house.p),"house destruction");
    for(auto id:squad)check(!g.entities[id-1].carrier,"orphaned infantry");
}
void splashAndGround(){
    Game g(-1,false,false,false,true);g.begin();
    auto* artillery=g.find(g.spawn(0,K::Bombard,{-36,-14}));
    auto* target=g.find(g.spawn(1,K::Wall,{3,-14}));
    auto* friendUnit=g.find(g.spawn(0,K::Tank,{3,-11}));
    auto aa=g.spawn(0,K::Interceptor,{-30,-15});
    g.refresh();
    check(g.give(Group{artillery->id,aa},{Act::Ground,target->p})==1,"force ground weapon selection");
    step(g,80);check(target->ratio()<1&&friendUnit->ratio()<1,"long-range HE on wall and friendly tank");
    check(artillery->order.type==Act::Ground&&g.sides[0].kills==1,"force ground cancelled early");
    auto time=artillery->lastFire;
    step(g,80);check(artillery->lastFire>time,"force ground did not repeat");
    g.give(Group{artillery->id},{Act::Idle});
    step(g,45);check(!g.find(target->id),"artillery didn't break wall");
    P at={-80,8};
    auto* shooter=g.find(g.spawn(0,K::Tank,{-90,8}));
    auto* victim=g.find(g.spawn(1,K::Wall,at));
    g.refresh();
    check(g.give(Group{shooter->id},{Act::Ground,at}),"direct ground fire");
    step(g,36);check(victim->ratio()<1,"direct fire missed standing structure");
    auto* nearby=g.find(g.spawn(0,K::Rifle,{-115,-24}));
    int kills=g.sides[0].kills,experience=shooter->killValue;
    g.damageArea(shooter->id,0,nearby->p,Hit::HE,100,3);
    check(nearby->hp==nearby->spec().hp-baseHit(Hit::HE,Armor::Cloth,100,.5f),"incorrect allied damage fraction");
    g.damageArea(shooter->id,0,nearby->p,Hit::HE,500,3);
    check(!nearby->alive&&g.sides[0].kills==kills&&experience==shooter->killValue,"friendly kill gave credit");
    check(g.fallen.size()==1,"corpse missing");
    step(g,59);check(g.fallen.size()==1,"corpse despawned early");
    step(g,1);check(g.fallen.empty(),"corpse did not expire in three seconds");
    Game drill(-1,false,true);
    auto tank=drill.first(0,K::Tank);
    drill.give(Group{tank->id},{Act::Move,{-34,5}});
    for(int i=0;i<68&&!drill.sides[0].crushed;i++)step(drill,1);
    check(tank->bump>0&&!drill.fallen.empty(),"crush feedback missing");
    step(drill,11);check(tank->bump==0,"crush feedback stuck");
}
void openings(){
    for(bool big:{false,true})for(auto f:{Faction::Gale,Faction::Seawall}){
        Game g(-1,true,false,true,big,false,false,f,rival(f),false,true);
        check(g.coast&&g.started&&g.arena.large==big,"coast preset");
        for(int s=0;s<2;s++){
            check(g.sides[s].online()&&g.technology(s)==3&&g.count(s,K::Bombard)&&g.count(s,K::Engineer)==3&&
                  g.count(s,K::Bastion)&&g.count(s,K::Citadel)&&g.count(s,K::Wall)==5&&g.count(s,K::MCV),"coast force");
            check(g.first(s,K::Airfield)->slots==3,"coast airfield count");
            for(auto& e:g.entities)if(e.alive&&e.side==s&&!building(e.kind)&&!flying(e.kind))
                if(!g.map(e.kind).pass(e.p))throw std::runtime_error("invalid coast spawn "+std::to_string(ix(e.kind))+" at "+std::to_string(e.p.x)+" "+std::to_string(e.p.z));
        }
        step(g,620);
        check(g.sides[0].earned&&g.sides[1].earned,"stalled mining");
    }
}
void oreTraffic(){
    {
        // In a crowded opening, count real deliveries separately from all supply income.
        Game g(0,true,false,false,true);g.use(1);
        TestPilot pilot(1);pilot.next=2000;
        for(int i=0;i<11&&g.winner<0;++i){
            int credits=g.sides[1].earned,beforeSupply=g.sides[1].seaIncome;
            for(int j=0;j<1200;++j){step(g,1);pilot.decide(g,i*1200+j);}
            int relayIncome=g.sides[1].seaIncome-beforeSupply;
            if(i>=4&&g.winner<0&&g.count(1,K::Hauler)>=3)
                check(g.sides[1].earned-credits>relayIncome+750,"AI refinery deadlock");
        }
    }
    for(int mine:{0,7}){
        Game g(-1,false,false,false,true);
        g.started=true;
        Id refinery=g.spawn(0,K::Refinery,g.arena.mines[mine].pad);
        g.refresh();
        Group workers;
        for(int i=0;i<3;++i){
            auto p=g.littoral.nearest({-179.f+i*2,0});
            workers.push_back(g.spawn(0,K::Hauler,p));
        }
        Order run{Act::Mine,g.arena.mines[mine].p,0,mine};run.refinery=refinery;
        check(g.give(workers,run)==1,"one truck per district");
        int deliveries[3]={};bool sea=false;
        for(int frame=0;frame<4800;++frame){
            bool loaded[3];
            for(int i=0;i<3;++i)loaded[i]=g.find(workers[i])->cargo!=0;
            step(g,1);
            for(int i=0;i<3;++i){
                auto& u=*g.find(workers[i]);
                sea|=u.seaborne;
                if(loaded[i]&&!u.cargo)++deliveries[i];
            }
        }
        int sum=0,active=0;
        for(auto n:deliveries){sum+=n;active+=n>0;}
        check(active==1&&sum>=20&&sum<=24,"exclusive deliveries on land and sea");
        check(mine==0||sea,"truck never went to sea");
        check(g.sides[0].earned==sum*g.arena.mines[mine].value,"duplicate or lost ore income");
    }
}
void islandOrders(){
    Game g(-1,false,false,false,true);g.begin();
    P target=g.grid.nearest(g.arena.mines[9].p+P{8,3});
    auto tank=g.first(0,K::Tank)->id,scout=g.first(0,K::Scout)->id;
    P origin=g.find(tank)->p;
    check(target!=World::invalid&&g.grid.pass(target),"no island landing spot");
    auto visits=g.grid.metrics.expansions;
    check(g.grid.route(origin,target).empty()&&g.grid.metrics.expansions==visits,"mainland A* exhausted on island move");
    check(g.give(Group{tank,scout},{Act::Move,target})==1,"cross-sea order filtered the wrong units");
    step(g,1350);
    check(close(g.find(scout)->p,target,2)&&close(g.find(tank)->p,origin,2),"land/sea formation stuck");
    auto ship=g.spawn(0,K::Lander,g.arena.ports[0]);
    auto* ferry=g.find(ship);
    auto rifle=g.first(0,K::Rifle)->id;
    auto* passenger=g.find(rifle);
    passenger->carrier=ship;passenger->alive=false;
    ferry->passengers.push_back(rifle);ferry->occupied=1;
    int lost=g.sides[0].losses;
    g.damageArea(tank,0,ferry->p,Hit::Naval,100000,4);
    check(!g.find(ship)&&!g.find(rifle)&&g.sides[0].losses==lost+2,"allied transport splash");
    check(!g.sides[1].kills&&!g.sides[0].kills,"allied passenger kill credit");
}
void disembark(){
    Game g(-1,false);g.begin();
    P dock=g.water.nearest({-57,11});
    auto ferry=g.spawn(0,K::Lander,dock);
    P spawn=g.littoral.nearest(dock+P{-4,0});
    auto id=g.spawn(0,K::Engineer,spawn);
    auto& worker=*g.find(id);
    check(worker.seaborne&&g.board(Group{id},ferry),"swimmer boarding");
    step(g,30);
    check(worker.carrier==ferry,"swimmer not aboard");
    P landing=g.grid.nearest(dock);
    check(g.use(ferry,landing),"disembark instruction");
    step(g,90);
    check(g.find(id)&&!worker.carrier&&g.grid.pass(worker.p)&&!worker.seaborne&&g.layer(worker)==Layer::Ground,"disembarked swimmer kept water layer");
}
void islandPickup(){
    // Calling the same ferry from separate shores cannot strand a rider
    // with an unreachable meeting point or permanently occupy a seat.
    for(K kind:{K::Lander,K::Lift}){
        Game g(-1,false,false,false,true);g.begin();
        P island=g.grid.nearest(g.arena.mines[9].p+P{7,1});
        Id soldier=g.spawn(0,K::Rifle,island);
        Id other=g.first(0,K::Rifle)->id;
        Id boat=g.spawn(0,kind,g.arena.ports[0]);
        check(g.board(Group{soldier},boat)==1,"remote island pickup denied");
        auto* carrier=g.find(boat);
        auto* rider=g.find(soldier);
        check(!g.grid.separateIslands(rider->p,rider->order.dest),"wrong beach for island pickup");
        auto appointment=carrier->order.dest;
        check(g.board(Group{other},boat)==0&&g.reservedSeats(*carrier)==1&&carrier->order.dest==appointment,
              "unreachable boarding reservation");
        for(int i=0;i<2350&&g.reservedSeats(*carrier);i++)step(g,1);
        check(carrier->occupied==1&&rider->carrier==boat&&!g.reservedSeats(*carrier),"island pickup stuck");
        check(g.find(other)&&g.find(other)->order.type!=Act::Board,"mainland rider lost previous order");
    }
}
void runwayQueue(){
    for(Faction faction:{Faction::Seawall,Faction::Gale}){
        Game g(-1,false,false,false,false,false,false,faction,rival(faction));g.begin();
        P origin{-32,-6};
        Id field=g.spawn(0,K::Airfield,origin);
        Group aircraft;
        for(int i=0;i<hangarSlots;i++){
            auto id=g.spawn(0,i%2?K::Bomber:K::Interceptor,origin+P{float(i-2)*2,5});
            aircraft.push_back(id);
            auto& plane=*g.find(id);
            plane.flight=Flight::Return;plane.rounds=0;
        }
        g.refresh();
        check(g.find(field)->slots==5&&!g.sides[0].online(),"queue blackout setup");
        step(g,120);
        int waiting=0,loading=0;
        for(auto id:aircraft){
            auto& plane=*g.find(id);
            waiting+=plane.flight==Flight::Holding;
            loading+=plane.flight==Flight::Loading;
            check(!plane.rounds&&!plane.resupply,"loaded during runway blackout");
        }
        check(waiting==4&&loading==1,"incorrect landing queue");
        g.spawn(0,K::Plant,{-22,-8});g.refresh();
        check(g.sides[0].online(),"power not restored");
        Group complete;
        for(int i=0;i<1250&&complete.size()<aircraft.size();++i){
            step(g,1);
            int onRunway=0;
            for(auto id:aircraft){
                auto& plane=*g.find(id);
                onRunway+=plane.onPad();
                check(plane.hangar==field&&g.find(field)->slots==hangarSlots,"lost slot in flight");
                if(plane.flight==Flight::Ready&&std::find(complete.begin(),complete.end(),id)==complete.end()){
                    check(plane.rounds==magazine(plane.kind),"left runway without full load");
                    complete.push_back(id);
                }
            }
            check(onRunway<=1,"two aircraft on single runway");
        }
        check(complete==aircraft,"waiting aircraft starved or jumped queue");
    }
}
void splashPreview(){
    Game g(-1,false,false,false,true);g.begin();
    auto& station=g.relays.front();
    auto& house=g.houses.front();
    check(!g.risksAllies(0,station.p,K::Cruiser,Hit::Naval),"neutral station marked friendly");
    station.side=0;house.side=0;
    check(g.risksAllies(0,station.p,K::Cruiser,Hit::Naval),"occupied station missed by preview");
    check(g.risksAllies(0,house.p,K::Bombard,Hit::HE),"garrison missed by preview");
    check(!g.risksAllies(1,house.p,K::Bombard,Hit::HE)&&!g.risksAllies(0,house.p,K::Carrier,Hit::Drone,true),
          "preview warned for opposing house or no-friendly-fire ammunition");
    P point{-111,0};
    auto id=g.spawn(0,K::Rifle,point+aim(2.16f)*5.9f);
    check(!g.risksAllies(0,point,K::Bomber,Hit::Bomb)&&g.risksAllies(0,point,K::Bomber,Hit::Bomb,true),
          "cluster spread ignored in preview");
    auto* soldier=g.find(id);
    float hp=soldier->hp;
    for(int i=burstSize(K::Bomber);i>0;--i)
        g.damageArea(0,0,point+salvoOffset(K::Bomber,i),Hit::Bomb,18,munitionRadius(K::Bomber,Hit::Bomb));
    check(soldier->hp<hp,"cluster spread did not match damage");
}
}
int main(){
    try{seaLanes();fortifications();hangars();objectives();splashAndGround();openings();oreTraffic();islandOrders();disembark();islandPickup();runwayQueue();splashPreview();std::cout<<"Coast scenarios passed\n";}
    catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
