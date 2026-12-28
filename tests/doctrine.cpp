#include "game.hpp"
#include <stdexcept>
#include <iostream>
using namespace forge;
namespace {
void check(bool v,const char* why){if(!v)throw std::runtime_error(why);}
void advance(Game& g,int n){while(n--){g.tick();g.sounds.clear();}}
Game arena(Faction f=Faction::Seawall,bool fog=false){
    Game g(-1,fog,false,false,true,false,false,f,rival(f));g.entities.clear();g.begin();
    g.spawn(0,K::Base,g.arena.bases[0]);g.spawn(1,K::Base,g.arena.bases[1]);g.refresh();g.visibility();return g;
}
void signals(){
    for(auto f:{Faction::Seawall,Faction::Gale})for(bool sea:{false,true}){
        auto g=arena(f,true);
        P at=sea?P{-264,18}:P{132,33};P site=at+P{15,0};
        Id truck=g.spawn(0,K::Hauler,at);auto& u=*g.find(truck);
        u.cargo=335;g.refresh();g.visibility();
        int bases=g.count(0,K::Base);
        check(!g.site(0,K::Plant,site).empty(),"remote site initially in range");
        check(g.use(truck)&&u.anchored,sea?"offshore deployment":"onshore deployment");
        check(g.site(0,K::Plant,site).empty(),sea?"offshore coverage":"onshore coverage");
        check(g.count(0,K::Base)==bases&&g.producer(0,K::Plant,truck)->id!=truck,"outpost provided a queue");
        check(!g.littoral.pass(at)&&!g.site(0,K::Plant,at).empty(),"outpost did not reserve footprint");
        check(g.use(truck)&&!u.anchored&&!g.site(0,K::Plant,site).empty()&&g.littoral.pass(at),"packing left a ghost radius");
        check(g.use(truck)&&g.give(Group{truck},{Act::Move,at+P{6,0}})==1,"order not accepted");
        advance(g,60);
        check(!u.anchored&&u.cargo==335&&dist(u.p,at)>3,"automatic pack lost cargo");
        check(g.use(truck),"second deployment");auto p=u.p;
        g.hit(truck,0,1,Hit::Orbital,90000);advance(g,2);
        check(!g.find(truck)&&g.littoral.pass(p)&&!g.site(0,K::Plant,site).empty(),"destroyed post still reserves site");
    }
}
void fortify(){
    auto g=arena();
    P at{140,26};
    Id id=g.spawn(0,K::Rifle,at+P{-6,0});
    auto count=g.houses.size();
    g.sides[0].cash=0;
    check(!g.use(id,at),"shelter was free");
    g.sides[0].cash=1000;
    check(!g.use(id,g.arena.mines[2].p)&&g.sides[0].cash==1000,"invalid site billed");
    check(g.use(id,at),"shelter order");
    g.give(Group{id},{Act::Idle});advance(g,60);
    check(g.houses.size()==count&&g.sides[0].cash==1000,"cancelled fort billed");
    check(g.use(id,at),"retry shelter");advance(g,100);
    check(g.houses.size()==count+1&&g.sides[0].cash==1000-fortPrice,"fort not constructed");
    auto& h=g.houses.back();
    check(h.fieldFort&&!g.grid.pass(at)&&h.passengers.size()==1&&h.side==0&&g.houseSeats(h)==2,"initial garrison");
    check(g.sides[0].pop==1&&!g.find(id),"builder lost");
    auto e=g.spawn(1,K::Rifle,at+P{8,0});g.find(e)->shot=20;advance(g,26);
    check(!g.find(e)||g.find(e)->ratio()<1,"fort did not fire");
    g.hit(e,0,0,Hit::Rifle,9999);
    advance(g,int(fortSeconds/timeStep)+2);
    check(!h.alive&&g.find(id)&&g.find(id)->ratio()==1&&g.grid.pass(at),"expired shelter did not free builder");
}
void explosives(){
    auto f=Faction::Gale;P at{140,26};
    for(bool drive:{false,true}){
        auto g=arena(f);
        auto sap=g.spawn(0,K::Sapper,at);
        auto tank=g.spawn(1,K::Tank,at+P{8,0});auto& u=*g.find(tank);u.shot=100;
        check(!g.use(sap,at)&&g.find(sap),"friendly explosives target");
        if(drive)check(g.give(Group{tank},{Act::Crush,at,sap}),"crush order");
        else check(g.use(sap,u.p,tank),"rush order");
        advance(g,75);
        check(!g.find(sap)&&g.find(tank)&&u.hp<u.spec().hp&&g.sides[0].losses==1,"breacher strike or crush failed");
        check(g.sides[1].crushed==int(drive)&&g.sides[1].kills==int(drive),"crush accounting");
        check(std::count_if(g.fallen.begin(),g.fallen.end(),[&](auto& body){return body.side==0;})<=1,"double body");
    }
    auto g=arena(f);
    auto sap=g.spawn(0,K::Sapper,at);auto rig=g.spawn(1,K::Hauler,at+P{8,0});
    check(g.use(sap,g.find(rig)->p,rig),"charge live vehicle");
    g.hit(sap,rig,1,Hit::Rifle,10000);advance(g,40);
    check(g.find(rig)->ratio()==1,"shooting breacher still detonated");
    Id port=g.spawn(0,K::Airfield,at+P{-12,10});
    auto jet=g.spawn(0,K::Interceptor,at+P{-9,0});g.refresh();
    check(g.find(port)->slots==1&&g.use(jet,g.find(rig)->p,rig),"attack dive");
    advance(g,80);
    check(!g.find(jet)&&g.find(port)->slots==0&&(!g.find(rig)||g.find(rig)->ratio()<1),"airstrike did not spend the aircraft and release its slot");
    jet=g.spawn(0,K::Interceptor,at+P{-9,0});auto target=g.spawn(1,K::Plant,at);
    check(g.use(jet,at,target),"second dive");g.give(Group{jet},{Act::Idle});advance(g,100);
    check(g.find(jet)&&g.find(target)->ratio()==1,"cancel dive");
}
void tactics(){
    for(auto f:{Faction::Gale,Faction::Seawall}){
        auto g=arena(f);P at{140,26};Id id=g.spawn(0,K::Tank,at);auto& t=*g.find(id);
        check(g.use(id)&&t.alternate&&t.weapon(Armor::Heavy)==(t.wing()?Hit::ATGM:Hit::HE),"toggle");
        check(!g.use(id),"instant toggle bypass");
        auto foe=g.spawn(1,K::Hauler,at+P{6,0});
        advance(g,15);check(!g.shots.empty()&&g.shots[0].ammo==t.weapon(Armor::Light),"alternate shell");
        advance(g,55);check(g.use(id)&&!t.alternate&&t.weapon(Armor::Light)==Hit::Cannon,"switch back");
        g.hit(foe,id,0,Hit::Orbital,99999);
        auto heavy=g.spawn(0,K::Siege,at+P{0,6});auto& u=*g.find(heavy);int hp=u.incoming(Hit::Cannon,100);
        check(g.use(heavy),"siege skill");advance(g,2);
        if(u.wing())check(u.incoming(Hit::Cannon,100)>hp&&!t.shield,"redline not exposed");
        else check(u.incoming(Hit::Cannon,100)<hp&&t.shield>0,"shield did not protect others");
    }
    auto g=arena(Faction::Seawall,true);
    auto id=g.spawn(0,K::Scout,{140,26});g.visibility();
    P target{112,26};
    check(!g.visible(target)&&g.use(id,target)&&g.visible(target),"flare vision");
    advance(g,260);check(!g.visible(target)&&g.seen(target),"permanent flare vision");
}
void supportPlay(){
    P at{140,26};
    for(auto f:{Faction::Seawall,Faction::Gale}){
        auto g=arena(f);
        auto m=g.spawn(0,K::Mortar,at);P p=at+P{12,0};
        auto target=g.spawn(1,K::Hauler,p);auto* truck=g.find(target);
        g.find(m)->shot=60;
        check(g.use(m,p),"mortar F");
        if(f==Faction::Gale){
            check(g.smoke.empty()&&g.zones.size()==1,"missing fire patch");
            auto ally=g.spawn(0,K::Hauler,p+P{1.5f,0});
            advance(g,45);check(truck->ratio()<g.find(ally)->ratio()&&g.find(ally)->ratio()<1,"fire patch damage or friendly fire");
            advance(g,160);check(g.zones.empty(),"burning ground never expired");
        }else check(g.smoke.size()==1&&g.zones.empty(),"smoke cover lost");
    }
    auto g=arena();
    auto cutter=g.spawn(0,K::Flak,at);
    check(g.use(cutter),"point defense");
    auto target=g.spawn(0,K::Tank,at+P{0,3});
    auto hp=g.find(target)->hp;
    g.shots.push_back({0,target,1,at+P{9,3},at+P{0,3},g.clock,.6f,Hit::ATGM,180,0});
    advance(g,18);
    check(g.find(target)->hp==hp&&g.intercepted[0]==1,"missile not intercepted");
    auto s=arena(Faction::Gale);
    auto med=s.spawn(0,K::Medic,at),rifle=s.spawn(0,K::Rifle,at+P{3,0});
    check(s.use(med)&&s.find(rifle)->stimulant>0,"Gale stimulant");
    check(s.use(rifle)&&s.find(rifle)->redline(),"missing assault mode");
    check(s.find(rifle)->incoming(Hit::Rifle,100)>100,"assault has no downside");
    advance(s,165);check(!s.find(rifle)->stimulant&&!s.find(rifle)->redline(),"assault never expires");
}
void frontline(){
    auto army=[](){
        auto g=arena(Faction::Gale,true);g.difficulty=2;
        g.sides[1].cash=4500;
        g.spawn(1,K::Refinery,{170,-18});g.spawn(1,K::Plant,{180,-29});
        g.refresh();return g;
    };
    for(int caseId=0;caseId<4;++caseId){
        auto g=army();P at{140,26};Id tank=g.spawn(1,K::Tank,at);auto& u=*g.find(tank);u.shot=10;
        K k=caseId==0||caseId==3?K::Engineer:caseId==1?K::Sapper:K::Hero;
        auto victim=g.spawn(0,k,at+P{-6,0});
        if(caseId==3){g.spawn(0,K::Plant,{82,28});g.spawn(0,K::Citadel,at+P{-10,0});}
        g.refresh();g.visibility();g.tacticsAI();
        if(!caseId){
            check(u.order.type==Act::Crush&&u.order.target==victim,"ignored clear engineer ram");
            g.difficulty=-1;advance(g,55);
            check(!g.find(victim)&&g.sides[1].crushed,"failed ram");
        }else check(u.order.type!=Act::Crush,"dangerous or impossible ram issued");
    }
    auto g=army();P home=g.first(1,K::Base)->p;
    g.spawn(1,K::Turret,home+P{-6,-3});g.refresh();
    P approach=home+P{-16,0};g.spawn(0,K::Rifle,approach);g.spawn(0,K::Rifle,home+P{-16,2});
    g.visibility();int cash=g.sides[1].cash;
    g.tacticsAI();
    auto* base=g.first(1,K::Base);
    check(!base->queue.empty()&&base->queue.front().kind==K::Wall&&g.count(1,K::Wall)==0,"wall queue");
    g.difficulty=-1;advance(g,25);g.difficulty=2;g.tacticsAI();
    int walls=g.count(1,K::Wall);
    check(walls>=3&&g.brain.wallRuns==1&&cash-g.sides[1].cash==walls*rule(K::Wall).cost,"wall accounting");
    check(!g.grid.line(approach,home+P{-5,0}),"wall did not block approach");
    auto handover=army();
    auto* command=handover.first(1,K::Base);
    check(handover.train(1,K::Barracks,command->id),"cannot stage busy construction queue");
    command->queue.front().fraction=1;
    handover.spawn(0,K::Rifle,approach);handover.spawn(0,K::Rifle,home+P{-16,2});
    handover.spawn(1,K::Turret,home+P{-6,-3});handover.refresh();handover.visibility();
    advance(handover,1);
    check(handover.count(1,K::Barracks)&&!command->queue.empty()&&command->queue.front().kind==K::Wall,
          "ordinary construction starved the defense decision");
    auto alert=army();
    for(int z:{-3,-1,1,3})alert.spawn(0,K::Rifle,home+P{-16,float(z)});
    alert.spawn(1,K::Hauler,home+P{9,8});alert.refresh();alert.visibility();
    alert.brain.savings=rule(K::Refinery).cost;
    alert.sides[1].cash=210;alert.tacticsAI();
    check(!alert.count(1,K::Wall,true),"spent the last reserves on a screen");
    alert.sides[1].cash=1080;alert.tacticsAI();
    check(alert.count(1,K::Wall,true),"infantry rush ignored while saving for expansion");
    auto quiet=army();quiet.visibility();quiet.tacticsAI();
    check(!quiet.count(1,K::Wall,true),"wall with no known approach");
    auto breach=army();
    auto a=breach.spawn(1,K::Tank,{140,26});auto b=breach.spawn(0,K::Wall,{134,26});
    breach.refresh();breach.visibility();
    breach.give(Group{a},{Act::Advance,{124,26}});breach.tacticsAI();
    check(breach.find(a)->order.type==Act::Attack&&breach.find(a)->order.target==b&&
        !breach.find(a)->orders.empty(),"no breach and resume");
}
void skyline(){
    for(Faction f:{Faction::Seawall,Faction::Gale}){
        auto g=arena(f);bool wing=f==Faction::Gale;
        for(auto k:{K::Academy,K::Lab,K::Plant,K::Plant,K::Plant,K::Plant})
            g.spawn(0,k,{135.f+g.entities.size()*6.f,-42});
        Id beam=g.spawn(0,K::Orbital,{130,-20}),pulse=g.spawn(0,K::Pulse,{140,-20});
        P p={140,30};Id ally=g.spawn(0,K::Tank,p+P{0,-5});g.find(ally)->shot=60;
        Id centre=g.spawn(1,K::Factory,p),rim=g.spawn(1,K::Hauler,p+P{11,0});
        g.find(beam)->cooldown=g.find(pulse)->cooldown=0;
        g.refresh();g.find(ally)->disarmed=7;
        check(g.use(pulse,p),"pulse");
        advance(g,81);
        check(g.find(centre)->silenced(),"EMP outage");
        check(wing?g.find(ally)->stimulant>0:!g.find(ally)->silenced(),"friendly pulse effect");
        check(g.use(beam,p),"orbital");advance(g,120);
        check(!g.find(centre)||g.find(centre)->ratio()<.5f,"missed primary");
        if(wing){
            check(g.find(rim)->ratio()==1,"early secondary");
            advance(g,22);
            check(!g.find(rim)||g.find(rim)->ratio()<1,"missing secondary");
        }else check(g.find(ally)->shield>0,"missing orbital shelter");
        check(g.find(ally)->ratio()==1,"super damaged allies");
        P enemy=g.first(1,K::Base)->p;
        g.find(beam)->cooldown=0;check(g.use(beam,enemy),"hq strike");
        advance(g,152);check(g.first(1,K::Base)&&g.first(1,K::Base)->ratio()>.25f,"fresh HQ one shot");
    }
}
void dropBehind(){
    for(auto f:{Faction::Seawall,Faction::Gale}){
        bool wing=f==Faction::Gale;
        auto g=arena(f,true);P at{140,26};
        Id plane=g.spawn(0,K::Lift,at);Id unit=g.spawn(0,K::Rifle,at+P{-2,0});
        check(g.board(Group{unit},plane),"boarding");advance(g,42);
        check(g.use(plane,at+P{9,0}),"landing command");advance(g,65);
        auto* u=g.find(unit);
        check(u&&(wing?u->stimulant>0:u->smoked),"missing landing support");
        advance(g,140);
        check(!u->stimulant&&!u->smoked,"permanent landing support");
        P region{83,-26};
        auto relay=g.spawn(0,K::Sentinel,at);
        auto foe=g.spawn(1,K::Scout,region);
        g.visibility();check(g.use(relay,region),"sweep");
        g.give(Group{foe},{Act::Move,region+P{36,0}});advance(g,90);
        check(!g.scans.empty()&&dist(g.find(foe)->p,region)>12,"radar follow fixture");
        if(wing)check(close(g.scans.back().p,g.find(foe)->p,1)&&g.find(relay)->marked>0,"target radar");
        else check(close(g.scans.back().p,region,.1f)&&!g.find(relay)->marked,"static radar");
        advance(g,130);check(g.scans.empty(),"scan did not expire");
    }
}
void counterplay(){
    P at{140,26};
    {
        auto g=arena();
        auto p=g.spawn(0,K::Mortar,at+P{-11,0});
        auto fire=g.spawn(1,K::Mortar,at+P{11,0});
        g.find(p)->shot=g.find(fire)->shot=20;
        check(g.use(fire,at),"ignition");advance(g,12);
        auto burn=g.spawn(1,K::Mortar,at+P{10,4});g.find(burn)->shot=20;
        check(g.use(burn,at+P{1,0}),"second fire");
        check(g.use(p,at)&&g.zones.size()==1&&g.zones.front().origin==burn,"foam must quench burning ground only");
        advance(g,14);check(!g.zones.empty()&&!g.smoke.empty(),"fresh incendiary suppressed by old smoke");
    }
    {
        auto g=arena();
        auto sapper=g.spawn(0,K::Sapper,at);
        auto target=g.spawn(0,K::Tank,at+P{-4,0});
        auto missile=[&](){
            auto pos=g.find(target)->p;
            g.shots.push_back({0,target,1,at+P{9,0},pos,g.clock,.55f,Hit::ATGM,180,0});
            g.effects.push_back({Fx::Fire,at+P{9,0},pos,g.clock,.55f,1,1.f,2,1,Hit::ATGM,target});
        };
        check(g.use(sapper),"screen mine");missile();advance(g,15);
        auto hp=g.find(target)->hp;
        check(hp<rule(K::Tank).hp&&!g.intercepted[0]&&!g.traps.empty(),"unarmed mine caught missile");
        advance(g,30);missile();advance(g,6);
        check(g.traps.empty()&&g.intercepted[0]==1&&g.find(target)->hp==hp,"armed mine failed to intercept");
        for(auto& f:g.effects)check(f.kind!=Fx::Fire||f.ammo!=Hit::ATGM||f.life<=0,"intercepted missile still drawn");
        missile();advance(g,20);
        check(g.find(target)->hp<hp&&g.intercepted[0]==1,"consumed screen stopped second missile");
    }
    {
        auto g=arena();auto medic=g.spawn(0,K::Mechanic,at);
        auto& tank=*g.find(g.spawn(0,K::Tank,at+P{4,0}));
        tank.marked=8;tank.slowed=8;tank.disarmed=8;
        check(g.use(medic),"repair cleanse");
        advance(g,11);
        check(tank.ratio()==1&&tank.marked==0&&tank.slowed==0&&tank.disarmed<7,"undamaged ally did not receive cleanse");
    }
}
void coverAI(){
    for(bool rich:{true,false}){
        auto g=arena(Faction::Gale,true);g.difficulty=2;
        auto centre=g.first(1,K::Base)->p;P at=centre+P{-10,0};
        g.sides[1].cash=rich?3000:fortPrice;
        g.brain.wallAfter=100;
        g.spawn(1,K::Refinery,{170,-18});g.spawn(1,K::Plant,{180,-29});
        auto soldier=g.spawn(1,K::Rifle,at);
        for(float dz:{-.8f,.8f}){
            auto id=g.spawn(0,K::Rifle,at+P{-10,dz});
            g.find(id)->shot=30;
        }
        g.refresh();g.visibility();g.tacticsAI();
        auto* u=g.find(soldier);
        check(u&&(u->order.type==Act::BuildFort)==rich,"defensive bunker economy");
        if(rich){
            g.difficulty=-1;advance(g,53);
            check(g.sides[1].cash==3000-fortPrice&&g.houses.back().fieldFort&&
                  g.houses.back().side==1&&g.houses.back().occupied==1,"opponent didn't occupy its paid fort");
        }
    }
}
void breakthrough(){
    auto g=arena(Faction::Gale);P at{140,26};
    auto hero=g.spawn(0,K::Hero,at);
    auto wall=g.spawn(1,K::Siege,at+P{5,0});
    auto screen=g.spawn(1,K::Tank,at+P{5,5});
    auto& siege=*g.find(wall);
    check(g.use(wall)&&siege.bracedHull()&&g.find(screen)->shield>0,"unpowered guard");
    auto hp=siege.hp;
    check(g.use(hero,at+P{10,0}),"dash through shield");
    check(!siege.bracedHull()&&!siege.shield&&siege.cooldown>0&&siege.hp==hp-baseHit(Hit::Ion,Armor::Super,heroSlash),
          "guard didn't break before slash");
    check(g.find(screen)->shield>0,"dash stripped a unit outside the corridor");
    advance(g,6);check(!g.find(screen)->shield,"broken generator still covering allies");
}
void decoys(){
    for(bool stacked:{false,true}){
        auto g=arena(Faction::Gale);P pos{254,-17};
        Id lance=g.spawn(0,K::Frigate,pos),escort=g.spawn(1,K::Cutter,pos+P{10,0});
        auto& u=*g.find(lance);auto& enemy=*g.find(escort);
        check(g.use(lance)&&g.use(escort),"echo test setup");
        if(stacked)check(g.use(g.spawn(1,K::Cutter,pos+P{10,4})),"second escort");
        auto hp=enemy.hp;u.turret=0;
        for(auto& e:g.entities)if(e.side)e.shot=60;
        check(g.give(Group{u.id},{Act::Attack,enemy.p,enemy.id})==1,"anti-ship attack");
        for(int i=0;i<15&&g.shots.empty();i++)advance(g,1);
        check(g.shots.size()==2&&!g.shots[0].amount&&g.shots[1].amount>0,"missing false echo");
        for(auto& e:g.entities)e.shot=60;
        advance(g,16);
        check(g.intercepted[1]==(stacked?2:1),"escort did not react to echo");
        check((hp==enemy.hp)==stacked,"decoy must absorb one interception but not two");
    }
    auto g=arena(Faction::Gale);P p{140,26};
    auto& fighter=*g.find(g.spawn(0,K::Interceptor,p));
    auto& target=*g.find(g.spawn(1,K::Gunship,p+P{8,0}));
    target.shot=60;
    check(g.give(Group{fighter.id},{Act::Attack,target.p,target.id})==1,"interceptor attack");
    for(int i=0;i<20&&g.shots.empty();i++)advance(g,1);
    check(fighter.rounds==3&&g.shots.size()==2&&g.shots.front().amount==0&&g.shots.back().amount>0,"initial decoy");
    g.shots.pop_back();
    auto hp=target.hp;
    for(auto& e:g.entities)e.shot=60;
    advance(g,12);
    check(target.hp==hp&&target.lastHit<0,"decoy damaged an aircraft");
    fighter.shot=0;
    for(int i=0;i<20&&g.shots.empty();i++)advance(g,1);
    check(fighter.rounds==2&&g.shots.size()==1&&g.shots.front().amount>0,"extra decoy after first round");
}
void sightAndDefense(){
    {
        auto g=arena(Faction::Gale,true);
        P at{140,26};
        Id engineer=g.spawn(0,K::Engineer,at+P{-12,0});
        Id prize=g.spawn(1,K::Lab,at+P{12,0});
        auto& building=*g.find(prize);
        g.refresh();g.visibility();
        check(!g.shown(building)&&!g.give(Group{engineer},{Act::Engineer,{},prize}),"started takeover without intelligence");
        building.marked=.3f;
        check(g.give(Group{engineer},{Act::Engineer,{},prize})==1,"visible takeover");
        advance(g,25);
        check(!g.shown(building)&&building.side==1&&g.find(engineer)->order.type==Act::Engineer&&
              g.find(engineer)->work==0&&g.find(engineer)->p.x>at.x-12,"lost sight interrupted route or started work");
        advance(g,230);
        check(building.side==0&&!g.find(engineer),"failed to reacquire known objective");
    }
    {
        auto g=arena(Faction::Gale,true);P at{254,-17};
        auto& launch=*g.find(g.spawn(0,K::Frigate,at));
        auto& deck=*g.find(g.spawn(1,K::Carrier,at+P{10,0}));
        deck.shot=80;launch.turret=0;g.refresh();g.visibility();
        check(g.shown(deck)&&g.interceptionRisk(launch,deck,Hit::AntiShip)&&g.interceptionRisk(launch,deck,Hit::Torpedo)
              &&!g.interceptionRisk(launch,deck,Hit::Rifle),"incorrect estimate for deck defenses");
        auto& tile=g.fog[World::id(deck.p)];tile=1;
        check(!g.shown(deck)&&!g.interceptionRisk(launch,deck,Hit::AntiShip),"disclosed hidden missile screen");tile=2;
        const float hp=deck.hp;
        check(g.give(Group{launch.id},{Act::Attack,deck.p,deck.id})==1,"attack carrier");
        advance(g,30);
        check(g.intercepted[1]==1&&deck.hp==hp&&deck.interceptTimer>2,"carrier failed to defend");
        advance(g,35);
        check(g.intercepted[1]==1&&deck.hp<hp,"deck ignored interception interval");
    }
}
}
int main()try{
    signals();fortify();explosives();tactics();supportPlay();frontline();skyline();dropBehind();counterplay();coverAI();breakthrough();decoys();sightAndDefense();std::cout<<"Doctrine scenarios passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
