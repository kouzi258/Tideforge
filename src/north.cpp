#include "campaign.hpp"

namespace forge {
namespace {
using D=Detachment;
using M=NorthMission;
Id add(Game& g,int side,D command,K k,P p,float delay=0){
    Id id=g.spawn(side,k,p);
    auto& unit=*g.find(id);
    unit.commandGroup=command;
    unit.deploy=delay;
    if(!building(k))unit.yaw=unit.turret=side?-pi/2:pi/2;
    else if(delay>0)g.effects.push_back({Fx::Deploy,p,p,g.clock,delay,side,unit.spec().width*.73f});
    return id;
}
Id civicSite(Game& g,Special feature,P p){
    int id=-int(g.relays.size()+g.houses.size()+1);
    auto& site=g.houses.emplace_back(K::House,id,p);
    site.feature=feature;
    site.hp=float(site.maxHealth());
    return id;
}
void refineryBelts(Game& g,int side,float delay){
    D group=side?D::Main:D::South;
    const int firstMine=side?0:8;
    for(int i=firstMine;i<firstMine+8;++i)add(g,side,group,K::Refinery,g.arena.mines[i].pad,delay);
}
void equipPort(Game& g,NorthMission& mission){
    auto port=[&](K kind,P p){return add(g,0,D::White,kind,p);};
    mission.portHQ=port(K::Base,M::port);
    mission.firstBarracks=port(K::Barracks,{1,-125});
    port(K::Factory,{-7,-138});port(K::Depot,{-9,-125});
    port(K::Plant,{-16,-144});port(K::Plant,{-16,-135});
    port(K::Academy,{5,-148});port(K::Airfield,{-6,-151});
    port(K::Shipyard,{-12,-103});
    for(size_t n=16;n<g.arena.mines.size();++n)
        mission.portMines.push_back(port(K::Refinery,g.arena.mines[n].pad));
    // A thin night watch on the far side of the vehicle depot.
    port(K::Rifle,{-10,-130});port(K::Rifle,{-13,-129});port(K::Rocket,{-18,-128});
    civicSite(g,Special::Terminal,{18,-121});
    civicSite(g,Special::Customs,{20,-138});
    civicSite(g,Special::Warehouse,{-22,-122});
    civicSite(g,Special::Warehouse,{29,-133});
}
void equipSouth(Game& g,NorthMission& mission){
    auto south=[&](K kind,P p){return add(g,0,D::South,kind,p);};
    mission.southHQ=south(K::Base,g.arena.bases[0]);
    for(float z:{112.f,121.f})for(float x:{-21.f,-13.f,-5.f,3.f,11.f})south(K::Plant,{x,z});
    for(float x:{-19.f,9.f}){
        south(K::Barracks,{x,81});south(K::Factory,{x,91});
        south(K::Sam,{x-3,75});
    }
    south(K::Academy,{-20,103});south(K::Depot,{-4,85});
    south(K::Airfield,{10,102});south(K::Shipyard,g.arena.ports[0]);
    for(float x:{-37.f,-26.f,-15.f,-5.f,5.f,16.f,27.f}){
        south(K::Turret,{x,62+float(int(x)&1)*3});
        south(K::Sam,{x+1,70});
    }
    for(float x:{-31.f,-10.f,11.f,24.f})south(K::Bastion,{x,76});
    for(float x:{-58.f,49.f})for(float z:{86.f,105.f})south(K::Turret,{x,z});
    refineryBelts(g,0,.5f);
}
void embark(Game& g,NorthMission& mission){
    auto flotilla=[&](K k,P p,int slot){
        Id id=add(g,0,D::Main,k,p);
        auto& u=*g.find(id);
        u.yaw=u.turret=.81f;u.groups=squadBit(1)|squadBit(slot);
        mission.flotilla.push_back(id);
        return id;
    };
    flotilla(K::Sub,{48,144},4);flotilla(K::Sub,{55,147},4);
    flotilla(K::Cutter,{38,148},4);flotilla(K::Cutter,{53,155},4);
    flotilla(K::Carrier,M::fleet,3);
    flotilla(K::Scout,{42,143},5);flotilla(K::Scout,{59,152},5);
    for(P berth:std::array<P,2>{P{35,157},P{44,162}}){
        auto id=flotilla(K::Lander,berth,2);
        auto& boat=*g.find(id);
        mission.transports.push_back(id);
        for(K k:{K::Rifle,K::Rifle,K::Rifle,K::Rocket,K::Marksman,K::Medic,K::Engineer,K::Engineer}){
            auto passenger=g.spawn(0,k,berth);
            auto& u=*g.find(passenger);
            u.alive=false;u.carrier=id;
            u.groups=squadBit(k==K::Engineer?6:7);
            if(k==K::Engineer)mission.engineers.push_back(passenger);
            boat.passengers.push_back(passenger);
            boat.occupied+=seatCost(boat.kind,k);
        }
    }
}
void raiseFlag(Game& g,Entity& b,int side,D ownership){
    b.side=side;b.commandGroup=ownership;b.faction=g.factions[side];
    b.hp=float(b.maxHealth());
    b.queue.clear();b.orders.clear();b.order={};b.target=0;
    b.hasRally=b.repair=b.assault=false;b.groups=0;b.reinforce=0;
    b.upgrades=0;b.marked=0;
    g.effects.push_back({Fx::Deploy,b.p,b.p,g.clock,1.1f,side,3.6f});
}
}
std::unique_ptr<Game> NorthMission::make(Campaign& c){
    auto game=std::make_unique<Game>(-1,true,false,false,true,false,false,Faction::Seawall,
                                     Faction::Gale,false,false,false,&northTheater());
    auto& g=*game;
    g.sides[0].cash=initialCash;
    equipPort(g,*this);equipSouth(g,*this);embark(g,*this);
    c.home=southHQ;
    for(auto p:std::array<P,3>{P{-24,12},P{19,27},P{-22,49}})
        civicSite(g,Special::Warehouse,p);
    civicSite(g,Special::Terminal,{20,51});civicSite(g,Special::Customs,{-26,38});
    // The power yard has real chain damage. The central drum is the most
    // exposed one on the north apron. No scripted damage or power switch.
    for(float x:{-21.f,-13.f,-5.f,3.f,11.f})for(float z:{-67.f,-61.f,-55.f}){
        auto id=civicSite(g,Special::Drum,{x,z});
        if(P{x,z}==fuel)oil=id;
    }
    // Bridge the four eight-cell gaps between columns. Each drum has
    // 6.5 cells of reach, leaving an open pedestrian lane on each side.
    for(float x:{-17.f,-9.f,-1.f,7.f})civicSite(g,Special::Drum,{x,-61});
    centre.brain.core=g.arena.bases[0];south.brain.core=g.arena.bases[1];
    occupation.brain.core=port;
    centre.brain.wave=south.brain.wave=36;
    occupation.brain.wave=1.e8f;
    g.refresh();g.visibility();g.begin();
    return game;
}
void Campaign::skipIntro(Game& g){
    if(!cinematic())return;
    // Exactly the same world and AI clocks as watching all of the opening.
    while(cinematic()&&g.winner<0&&g.started&&g.frame<NorthMission::handover){
        g.tick();step(g);g.sounds.clear();
    }
    g.cue(Cue::Ready,NorthMission::fleet);
}
void NorthMission::touchdown(Game& g,Entity& soldier){
    shoreGuard.push_back(soldier.id);
    auto* hq=g.find(portHQ);
    if(soldier.kind==K::Engineer&&hq){
        auto* b=g.find(soldier.p.z< -132?portHQ:firstBarracks);
        if(!b)b=hq;
        soldier.order={Act::Engineer,b->p,b->id,-1,World::invalid,b->side};
    }else soldier.order={Act::Advance,{-10,-130}};
}
void NorthMission::raid(Campaign& c,Game& g){
    const int t=g.frame;
    if(t==1||t==24){
        P target=t==1?P{9,-137}:P{6,-126};
        auto& plane=*g.find(c.launch(g,1,target));
        plane.commandGroup=D::Occupation;
        plane.p=plane.previous={t==1?60.f:64.f,target.z};
        for(int i=0;i<int(plane.passengers.size());++i){
            auto& u=g.entities[plane.passengers[i]-1];
            u.commandGroup=D::Occupation;
            u.kind=i==2?K::Engineer:i==1?K::Rocket:i==4?K::Rocket:K::Rifle;
            u.hp=float(u.maxHealth());u.p=u.previous=plane.p;
        }
    }
    if(!fell&&g.find(portHQ)->side==1){
        fell=true;g.cameraReveal=port;g.cameraRadius=36;
        for(auto& e:g.entities)if(e.alive&&e.commandGroup==D::White&&building(e.kind))
            raiseFlag(g,e,1,D::Occupation);
        g.refresh();g.visibility();
    }
    if(t==12*20){g.cameraRadius=0;g.visibility();}
    if(t==cut){
        g.cameraReveal=g.arena.bases[1];g.cameraRadius=66;
        centralHQ=c.target=add(g,1,D::Main,K::MCV,g.arena.bases[1]);
        g.refresh();g.visibility();g.cue(Cue::Motor,g.arena.bases[1]);
    }
    if(t==cut+5)g.use(centralHQ);
    if(t==induction){
        for(float z:{-65.f,-56.f})for(float x:{-17.f,-9.f,-1.f,7.f})
            plants.push_back(add(g,1,D::Main,K::Plant,{x,z},1.f));
        g.cue(Cue::Place,power);
    }
    if(t==17*20){
        refineryBelts(g,1,1.15f);
        add(g,1,D::Main,K::Academy,{-5,-43},1.1f);
        add(g,1,D::Main,K::Depot,{-5,-19},1.1f);
    }
    if(t==18*20||t==19*20||t==20*20){
        for(float x:{-19.f,9.f}){
            K kind=t==18*20?K::Barracks:t==19*20?K::Factory:K::Airfield;
            float z=kind==K::Barracks?-15.f:kind==K::Factory?-27.f:-40.f;
            add(g,1,D::Main,kind,{x,z},1.26f);
        }
        g.cue(Cue::Place,g.arena.bases[1]);
    }
    if(t==21*20){
        for(float x:{-30.f,-19.f,-8.f,3.f,14.f,25.f}){
            add(g,1,D::Main,K::Turret,{x,1},1);
            if(x!=-8&&x!=3)add(g,1,D::Main,K::Sam,{x,-6},1);
        }
        for(float x:{-24.f,14.f}){
            add(g,1,D::Main,K::Turret,{x,-49},.9f);
            add(g,1,D::Main,K::Sam,{x,-35},.9f);
        }
        for(P p:std::array<P,3>{P{64,32},P{60,-40},P{52,11}})
            add(g,1,D::Main,K::Turret,p,1.f);
    }
    if(t==fuelCut){g.cameraReveal=power;g.cameraRadius=46;g.visibility();}
    if(t==lineCut-25)deploy(g);
    if(t==lineCut){g.cameraReveal=front;g.cameraRadius=51;g.visibility();}
    if(t==fleetCut){g.cameraRadius=0;g.cameraReveal=World::invalid;g.visibility();}
    if(t==handover){
        g.messages.clear();g.sounds.clear();
        change(c,g,Stage::Channel);
        g.cue(Cue::Ready,fleet);
    }
}

void NorthMission::deploy(Game& g){
    // The lead companies meet at the central road. The southern garrison
    // has a smaller mobile force, backed by two lines of fixed defences.
    for(int side:{0,1}){
        auto group=side?D::Main:D::South;
        for(int i=0;i<(side?27:18);++i){
            constexpr K line[]={K::Rifle,K::Tank,K::Rocket,K::Rifle,K::Scout,K::Rocket,K::Rifle,K::Tank,K::Rocket,
                K::Medic,K::Tank,K::Flak,K::Tank,K::Gun,K::Rifle,K::Rocket,K::Medic,K::Tank,
                K::Tank,K::Rifle,K::Scout,K::Rifle,K::Rocket,K::Rifle,K::Tank,K::Flak,K::Medic};
            P p{-19.f+3.65f*(i%9),side?20.f-4.15f*(i/9):46.f+4.15f*(i/9)};
            Id id=add(g,side,group,line[i],g.grid.nearest(p,5));
            auto& u=*g.find(id);
            u.order={Act::Advance,{p.x,side?43.f:23.f}};
        }
    }
    // The channel guard doesn't join the land battle. Escorts and the
    // carrier can neutralize all three threats without a scripted loss.
    channelGuard.push_back(add(g,1,D::Main,K::Frigate,{71,86}));
    channelGuard.push_back(add(g,1,D::Main,K::Sub,{75,13}));
    channelGuard.push_back(add(g,1,D::Main,K::Frigate,{68,-23}));
    for(P p:std::array<P,2>{P{83,64},P{88,39}})airPatrol.push_back(add(g,1,D::Main,K::Gunship,p));
    // The island pickets answer to the port officer. A spotter watches
    // the water while the other soldiers wait behind the crest.
    auto picket=[&](Outpost& post,P point,K weapon,K escort){
        post.lookout=point;
        auto station=[&](K kind,P p){
            auto id=add(g,1,D::Occupation,kind,g.grid.nearest(p,4));
            auto& soldier=*g.find(id);
            soldier.order={Act::Hold};
            soldier.yaw=soldier.turret=pi;
            post.troops.push_back(id);
        };
        station(K::Marksman,point+P{0,2});
        station(weapon,point+P{6,1});
        station(escort,point+P{4,-4});
    };
    picket(outposts[0],{83,74},K::Mortar,K::Rocket);
    picket(outposts[1],{90,15},K::Gun,K::Rifle);
    picket(outposts[2],{84,-22},K::Mortar,K::Tank);
    g.refresh();g.visibility();
}
Group NorthMission::team(const Game& g,int slot)const{
    Group list;
    for(auto& u:g.entities)if(u.playerOwned()&&u.ready()&&!building(u.kind)&&(u.groups&squadBit(slot)))list.push_back(u.id);
    return list;
}
int NorthMission::alivePlants(const Game& g)const{
    return int(std::count_if(plants.begin(),plants.end(),[&](Id id){
        auto* u=g.find(id);return u&&u->under(1);
    }));
}
P NorthMission::objective(const Game& g)const{
    switch(stage){
        case Stage::Raid:return g.frame<cut?port:g.frame<fuelCut?g.arena.bases[1]:
            g.frame<lineCut?power:g.frame<fleetCut?front:fleet;
        case Stage::Channel:return channel[std::min(int(channel.size())-1,bearing)];
        case Stage::Beach:return quay;
        case Stage::TakePort:return port;
        case Stage::Power:return g.find(oil)?fuel:power;
        default:return g.arena.bases[1];
    }
}
void NorthMission::change(Campaign& c,Game& g,Stage phase){
    stage=phase;changedAt=g.frame;
    if(phase==Stage::Channel||phase==Stage::Beach||phase==Stage::Power||phase==Stage::Pincer)
        c.savePoint=true;
    if(phase==Stage::Victory||phase==Stage::Defeat){
        g.winner=phase==Stage::Victory?0:1;
        g.tension.tick(timeStep,false,g.winner);
        return;
    }
    g.cue(phase==Stage::Beach?Cue::Sonar:Cue::Select,objective(g));
}
void NorthMission::occupationFalls(Game& g){
    portTakenAt=g.frame;
    for(auto& e:g.entities)if(e.alive&&building(e.kind)&&
        (e.commandGroup==D::Occupation||e.id==portHQ))raiseFlag(g,e,0,D::Main);
    for(Id id:portMines)if(auto* refinery=g.find(id);refinery&&refinery->playerOwned()&&
        g.mineFree(refinery->rallyMine,0)&&g.sides[0].pop<maxUnits)g.exitFactory(*refinery,K::Hauler);
    // Restore the captured harbour's radio and reveal the fuel pipeline
    // for the first strike. This is a finite scouting pass, not omniscience.
    g.scans.push_back({portHQ,0,K::Scout,power,g.clock,19});
    g.effects.push_back({Fx::Scan,power,power,g.clock,19,0,blastRadius(K::Scout)});
    g.refresh();g.visibility();
    g.cue(Cue::Credit,port);
    g.notify(L"北港回到我军手中   ·   开放两次空投",1,6);
}
void NorthMission::step(Campaign& c,Game& g){
    if(intro()){
        raid(c,g);
        if(intro())return;
    }
    auto fail=[&](const wchar_t* reason){
        result=reason;change(c,g,Stage::Defeat);
    };
    auto* hq=g.find(portHQ);
    auto* southBase=g.find(southHQ);
    auto* centreBase=g.find(centralHQ);
    if(!southBase||southBase->side!=0){fail(L"南线失守。尽快夺下北港，从后方切断岚翼电力。");return;}
    if(!portTakenAt){
        if(hq&&hq->playerOwned()){
            occupationFalls(g);
            c.available=2;
            change(c,g,Stage::Power);
        }else{
            if(!g.count(0,K::Engineer,true)){
                fail(L"工程队已全军覆没。先让步兵清理守军，再派工程师接管指挥部。");return;
            }
            if(stage==Stage::Channel){
                for(auto id:transports)if(auto* ferry=g.find(id)){
                    while(bearing<int(channel.size())-1&&ferry->p.z<channel[bearing].z+5)++bearing;
                    if(ferry->p.z<=-80&&ferry->p.x<=64){
                        escaped=true;change(c,g,Stage::Beach);break;
                    }
                }
            }
            if(!landed)for(auto& e:g.entities)if(e.playerOwned()&&e.alive&&infantry(e.kind)&&e.p.z< -101&&!e.seaborne){
                landed=true;landingAt=g.frame;change(c,g,Stage::TakePort);break;
            }
        }
    }
    if(portTakenAt){
        if(!centreBase||centreBase->side!=1){
            result=L"岚翼中岛指挥部已被摧毁，北港航线恢复通航。";
            change(c,g,Stage::Victory);return;
        }
        if(!blackOut&&(!g.sides[1].online()||alivePlants(g)==0)){
            blackOut=true;
            g.notify(L"敌方电网瘫痪  ·  南线开始总攻",1,5);
            change(c,g,Stage::Pincer);
        }
        bool force=g.holdingCount(0)>0||c.available||!c.flights.empty()||!c.chutes.empty();
        if(!force)for(auto& u:g.entities)if(u.playerOwned()&&u.alive&&militaryUnit(u.kind)){force=true;break;}
        if(!force){fail(L"北线突击部队已被歼灭。守住北港，利用机场和重工厂继续增援。");return;}
    }
    frontOrders(g);
}
}
