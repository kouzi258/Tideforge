#include "game.hpp"
#include <iostream>
#include <stdexcept>
using namespace forge;
namespace {
void check(bool ok,const char* msg){if(!ok)throw std::runtime_error(msg);}
void step(Game& g,int ticks=1){while(ticks--){g.tick();g.sounds.clear();}}
void districts(bool large){
    Game g(-1,false,false,false,large);
    bool valid=true;int sea=0,land=0,hosp=0,repair=0;
    for(auto& s:g.relays){
        if(s.supply())(s.seaborne?sea:land)++;
        check(s.spec().armor==(s.seaborne?Armor::Hull:Armor::Concrete),"invalid service armour");
        if(s.service==Service::Hospital)++hosp;
        if(s.service==Service::Workshop)++repair;
        if(g.offshore(s.p)!=s.seaborne||(!s.supply()&&s.seaborne)){
            std::cout<<"invalid service "<<s.id<<" at "<<s.p.x<<","<<s.p.z<<"\n";valid=false;
        }
    }
    check(land==1&&sea==2&&hosp==2&&repair==2,"invalid neutral mix");
    for(auto& e:g.entities)if(!command(e.kind))e.alive=false;
    g.started=true;
    for(int i=0;i<int(g.arena.mines.size());i++){
        const auto& m=g.arena.mines[i];
        auto id=g.spawn(0,K::Hauler,m.pad+P{9,5});g.find(id)->anchored=true;
        auto site=g.site(0,K::Refinery,m.pad);
        g.find(id)->alive=false;
        if(!site.empty()||g.offshore(m.p)!=g.offshore(m.pad)||!g.littoral.line(m.loadPoint(),m.unloadPoint())||
           g.padAt(m.pad)!=i||g.padCursor(m.p)!=m.pad||dist(m.p,m.pad)!=12.f||m.value!=250){
            std::cout<<"bad deposit large="<<large<<" index="<<i<<" land="<<!g.offshore(m.p)<<"/"<<!g.offshore(m.pad)
                     <<" site="<<site.empty()<<" lane="<<g.littoral.line(m.loadPoint(),m.unloadPoint())<<"\n";valid=false;
        }
        check(!g.site(0,K::Refinery,m.p).empty()&&!g.site(0,K::Refinery,m.pad+P{1,0}).empty(),"illegal free refinery");
        check(!g.site(0,K::Plant,m.pad).empty(),"reserved mining pad obstructed");
        g.find(g.spawn(0,K::Refinery,m.pad))->deploy=1.1f;
    }
    g.refresh();step(g,22);
    for(int i=0;i<int(g.arena.mines.size());++i)if(!g.minerAt(i)){
        std::cout<<"missing truck at "<<i<<"\n";valid=false;
    }
    step(g,199);
    check(g.sides[0].earned==0,"early deposit");
    for(int trip=1;trip<=6;trip++){
        if(trip>1)step(g,199);
        step(g);
        if(g.sides[0].earned!=trip*250*int(g.arena.mines.size())){
            std::cout<<"trip "<<trip<<" collected "<<g.sides[0].earned<<" vs "<<trip*250*g.arena.mines.size()<<"\n";
            for(auto& u:g.entities)if(u.alive&&u.kind==K::Refinery&&u.nextIncome!=g.frame+200)std::cout<<" late "<<u.rallyMine;
            std::cout<<"\n";valid=false;break;
        }
    }
    check(valid,"invalid mining district");
}
void industry(bool large){
    Game g(-1,true,false,false,large);
    check(g.use(1),"deploy MCV");step(g,60);
    auto& h=*g.find(1);auto p=g.arena.mines[0].pad;
    check(g.site(0,K::Refinery,p).empty(),"first pad unreachable");
    check(g.train(0,K::Refinery)&&g.train(0,K::Sam),"two independent slots");
    check(!g.train(0,K::Plant)&&!g.train(0,K::Turret),"one production slot each");
    check(g.sides[0].cash==4000-2500-rule(K::Sam).cost,"opening costs");
    step(g,140);
    check(h.readyKit(K::Sam)>=0&&h.queue[h.lane(K::Refinery)].fraction>.76f,"parallel progress");
    check(g.cancel(1,h.lane(K::Sam))&&g.train(0,K::Wall),"cancel second slot only");
    step(g,45);
    check(h.readyKit(K::Refinery)>=0&&h.readyKit(K::Wall)>=0,"both kits reserved");
    P spot=h.p+P{0,9};
    check(g.place(1,spot,K::Wall)!=0&&h.queue.size()==1&&h.readyKit(K::Refinery)==0,"specific deployment");
    auto ref=g.place(1,p,K::Refinery);check(ref!=0,"first refinery");
    step(g,22);auto* truck=g.minerAt(0);
    check(truck&&g.find(ref)->rallyMine==0,"automatic exclusive pair");
    check(!g.rally(ref,g.arena.mines[2].p,2),"wrong deposit");
    check(g.train(0,K::Hauler)&&g.train(0,K::Hauler),"reserve vehicles");
    for(int i=0;i<1200;++i){step(g);check(g.sides[0].earned==((i+1)/200)*250,"per-deposit rate / standby parking");}
    check(g.count(0,K::Hauler)==3&&g.sides[0].earned==1500,"one minute");
    Group spare;
    for(auto& e:g.entities)if(e.kind==K::Hauler&&e.id!=truck->id)spare.push_back(e.id);
    auto order=Order{Act::Mine,g.arena.mines[0].p,0,0};
    check(g.give(spare,order)==0,"stacked assignment");
    g.hit(truck->id,0,1,Hit::Cannon,50000);
    check(g.give(spare,order)==1,"one replacement from group");
    step(g,300);check(g.sides[0].earned==1750,"replacement delivery");
    g.hit(ref,0,1,Hit::Cannon,50000);step(g,220);
    check(!g.minerAt(0)&&g.sides[0].earned==1750&&!g.give(spare,order),"orphaned cargo");
}
int run(bool large,int team,int goal){
    Game g(-1,false,false,false,large);
    for(auto& e:g.entities)if(!command(e.kind))e.alive=false;
    Relay& s=g.relays[goal];
    auto id=g.spawn(team,K::Engineer,g.arena.bases[team]+P{team?-6.f:6.f,0});
    check(g.give(Group{id},{Act::Engineer,s.p,s.id})==1,"engineer dispatch");
    for(int i=0;i<2200&&s.side!=team;++i)step(g);
    if(s.side!=team)std::cout<<"unreachable "<<s.id<<" side "<<team<<"\n";
    check(s.side==team,"unreachable neutral");
    return g.frame;
}
void surveyWithGuards(){
    Game g(-1,true);
    for(auto& e:g.entities)if(!command(e.kind))e.alive=false;
    check(g.use(g.first(1,K::MCV)->id),"red deployment");step(g,60);
    auto* commandPost=g.first(1,K::Base);
    auto first=g.arena.mines[1].pad,second=g.arena.mines[3].pad;
    g.spawn(1,K::Refinery,first);
    auto id=g.spawn(1,K::Rifle,second);
    g.refresh();g.visibility();g.difficulty=3;
    check(!g.site(1,K::Refinery,second).empty(),"occupied pad accepted");
    g.expandAI(*commandPost,2);
    check(g.brain.expansion==3&&g.find(id)->order.type==Act::Move,"guard blocked safe expansion");
    check(!g.site(1,K::Refinery,second).empty(),"survey displaced defender instantly");
    g.difficulty=-1;step(g,100);
    check(g.site(1,K::Refinery,second).empty(),"guard failed to yield the construction site");
}
void supplyNetwork(bool large){
    Game g(-1,false,false,false,large);
    for(auto& e:g.entities)if(!command(e.kind))e.alive=false;
    const auto opening=g.sides[0].cash;
    for(auto& s:g.relays)if(s.supply()){
        Id id=g.spawn(0,K::Engineer,g.littoral.nearest(s.p+P{4,0}));
        check(g.give(Group{id},{Act::Engineer,s.p,s.id})==1,"three-way capture rejected");
    }
    step(g,79);check(!g.sides[0].earned,"premature supply prize");
    step(g);
    auto payout=[&](int n){
        auto& p=g.sides[0];
        check(p.earned==n&&p.seaIncome==n&&p.cash==opening+n,"supply cash or ledger mismatch");
    };
    payout(3*500);
    for(int i=0;i<12;++i){
        step(g,99);payout(1500+i*90);
        step(g);payout(1500+(i+1)*90);
    }
    for(auto& s:g.relays)if(s.supply()&&s.seaborne)g.hit(s.id,0,1,Hit::Cannon,99999);
    step(g,100);payout(1500+1080+30);
}
void services(bool large){
    const auto a=run(large,0,2),b=run(large,1,2);
    std::cout<<"land rush map "<<large<<" "<<a*timeStep<<" vs "<<b*timeStep<<"s\n";
    check(std::abs(a-b)<50,"land supply rush asymmetry");
    // Both spawns must be able to reach either coast, as well as the
    // other team's service buildings, without manual waypoint orders.
    for(int goal:{0,1,3,4,5,6}){
        auto blue=run(large,0,goal),red=run(large,1,goal);
        std::cout<<"facility "<<goal<<" on "<<large<<" "<<blue*timeStep<<" vs "<<red*timeStep<<"s\n";
    }
    Game g(-1,false,false,false,large);
    for(auto& e:g.entities)if(!command(e.kind))e.alive=false;
    auto capture=[&](int side,int i){
        auto& s=g.relays[i];Id id=g.spawn(side,K::Engineer,g.littoral.nearest(s.p+P{4,0}));
        check(g.give(Group{id},{Act::Engineer,s.p,s.id})==1,"capture rejected");
        step(g,80);check(s.side==side&&!g.find(id),"engineer did not capture");
    };
    capture(0,2);
    check(g.sides[0].earned==500,"first capture");
    step(g,99);check(g.sides[0].earned==500,"supply early tick");
    step(g);check(g.sides[0].earned==530,"supply income");
    capture(1,2);check(!g.sides[1].earned,"recapture bounty");
    step(g,100);check(g.sides[1].earned==30,"ongoing income");
    g.hit(g.relays[2].id,0,0,Hit::Cannon,99999);
    check(!g.relays[2].alive,"destroyed supply");
    capture(0,3);capture(0,4);
    auto* man=g.find(g.spawn(0,K::Rocket,g.arena.bases[0]+P{5,0}));
    auto* tank=g.find(g.spawn(0,K::Tank,g.arena.bases[0]+P{8,0}));
    man->hp=tank->hp=50;
    step(g,20);
    check(std::abs(man->hp-50-.0065f*man->maxHealth())<.01f&&tank->hp==50,"global hospital non-stacking");
    capture(0,5);step(g,20);
    check(tank->hp>50&&g.sides[0].earned==530&&g.sides[1].earned==30,"workshop or destroyed supply");
    g.hit(g.relays[5].id,0,1,Hit::Cannon,99999);auto hp=tank->hp;
    step(g,60);check(hp==tank->hp,"workshop survives destruction");
}
}
int main(){
    try{
        surveyWithGuards();
        for(bool large:{false,true}){districts(large);industry(large);supplyNetwork(large);services(large);}
        std::cout<<"industry OK\n";return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
