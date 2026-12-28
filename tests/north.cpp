#include "campaign.hpp"
#include <iostream>
#include <stdexcept>

using namespace forge;
namespace {
using D=Detachment;
using M=NorthMission;
using Stage=NorthStage;
void check(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
struct Run {
    Campaign script;
    std::unique_ptr<Game> game;
    Game& g;
    M& m;
    explicit Run(int level):script(Chapter::North,level),game(script.make()),g(*game),m(*script.north){}
    void go(int frame){
        while(g.frame<frame&&g.winner<0){g.tick();script.step(g);g.sounds.clear();}
    }
    void next(int ticks){go(g.frame+ticks);}
    int count(D group,int side,K k)const{
        return int(std::count_if(g.entities.begin(),g.entities.end(),[&](auto& e){
            return e.alive&&e.side==side&&e.commandGroup==group&&e.kind==k;
        }));
    }
    void skip(){script.skipIntro(g);}
};
void coast(){
    Run run(2);
    auto& g=run.g;
    const auto& a=g.arena;
    check(a.north&&a.spanZ()>1.7f*a.spanX()&&a.large&&g.mist,"distinct vertical coast");
    check(!battlefield().north&&!battlefield(true).north,"no campaign terrain in either training map");
    check(a.mines.size()==18,"eight ore lanes per central army, two more at port");
    check(g.grid.separateIslands(M::port,M::front)&&!g.grid.separateIslands(a.bases[0],a.bases[1]),
          "main island connected, northern port separated by water");
    check(g.grid.landRegion(M::quay)==g.grid.landRegion(M::port),"landing on northern island");
    for(auto p:{M::quay,M::beach})check(g.landing(K::Lander,p).valid(),"landing sites reachable");
    for(auto& dock:northPiers)check(!g.water.pass(dock.p)&&!g.littoral.pass(dock.p),"cranes block navigation");
    auto route=g.water.route(M::fleet,M::gate);
    check(!route.empty()&&close(route.back(),M::gate,1),"fleet route");
    check(std::any_of(route.begin(),route.end(),[](P p){return p.x>65&&std::abs(p.z)<70;}),"follow the east channel");
    for(auto p:M::channel)check(g.water.pass(p),"all marked bearings must be navigable");
    for(auto& lane:a.mines)
        check(g.littoral.line(lane.loadPoint(),lane.unloadPoint()),"clear ore lanes");
    run.skip();
    for(auto& e:g.entities)if(e.alive&&!flying(e.kind)){
        if(building(e.kind)){
            for(auto& b:g.entities)if(b.alive&&b.id<e.id&&building(b.kind)){
                check(std::abs(b.p.x-e.p.x)>=(b.spec().width+e.spec().width)*.5f||
                      std::abs(b.p.z-e.p.z)>=(b.spec().depth+e.spec().depth)*.5f,"overlapping structures");
            }
            for(float x:{-.48f,.48f})for(float z:{-.48f,.48f}){
                auto corner=e.p+P{x*e.spec().width,z*e.spec().depth};
                check((g.atSea(e)?g.water:g.grid).onLand(corner),"structure on bank or rock");
            }
        }else check(g.map(e.kind).pass(e.p),"deployed unit inside an obstacle");
    }
}
void story(){
    Run r(1);
    auto& g=r.g;auto& m=r.m;
    auto* hq=g.find(m.portHQ);
    check(hq&&hq->side==0&&hq->commandGroup==D::White&&g.visible(M::port)&&!hq->playerOwned(),"white port live feed");
    check(g.shown(*g.find(m.southHQ))&&!g.homeSite(0),"southern ally sight is independent of ownership");
    check(!g.use(m.southHQ)&&!g.sell(m.portHQ)&&!g.repair(m.portHQ),"cannot transform/sell/repair allied HQ");
    check(!g.train(0,K::Plant,m.portHQ)&&g.producer(0,K::Rifle)==nullptr,"no production on shared sight");
    r.go(95);
    check(r.script.flights.size()==2&&r.script.chutes.size()>=6&&hq->side==0,"real overlapping sorties");
    r.go(165);
    check(std::any_of(g.entities.begin(),g.entities.end(),[&](auto& e){
        return e.kind==K::Engineer&&e.alive&&e.order.target==m.portHQ&&e.work>0;
    }),"an actual hostile engineer works on the HQ");
    r.go(241);
    check(hq->side==1&&hq->commandGroup==D::Occupation&&m.fell,"engineer captured the port");
    check(!g.shown(*hq)&&!g.visible(hq->p)&&g.seen(hq->p),"the white feed goes dark");
    r.go(M::cut+16);
    check(g.find(m.centralHQ)->kind==K::MCV&&g.find(m.centralHQ)->transform>0,"MCV actually deploys");
    r.go(M::handover);
    check(g.find(m.centralHQ)->kind==K::Base&&m.stage==Stage::Channel&&!r.script.cinematic(),"handover");
    check(!g.shown(*g.find(m.centralHQ))&&g.cameraRadius==0&&g.mist,"cinematic reveal ended");
    for(K k:{K::Factory,K::Barracks,K::Airfield})check(g.count(1,k)==2,"two central production lines of each kind");
    check(r.count(D::Main,1,K::Hauler)==8&&r.count(D::South,0,K::Hauler)==8,"eight working haulers each");
    auto defences=[&](D owner,int side){
        return r.count(owner,side,K::Turret)+r.count(owner,side,K::Sam)+r.count(owner,side,K::Bastion);
    };
    check(defences(D::South,0)>defences(D::Main,1)&&defences(D::South,0)>=20,"stronger southern defences");
    check(g.count(0,K::Lander)==2&&g.count(0,K::Scout)==2&&g.count(0,K::Carrier)==1&&
          g.count(0,K::Sub)==2&&g.count(0,K::Cutter)==2&&m.flotilla.size()==9,"exact player flotilla");
    for(auto id:m.transports){
        auto* boat=g.find(id);
        check(boat&&boat->occupied==capacity(K::Lander)&&boat->passengers.size()==8,"two full holds");
        for(auto p:boat->passengers)check(!g.find(p)&&g.entities[p-1].carrier==id,"honest cargo ids");
    }
    check(g.count(0,K::Engineer,true)==4&&g.sides[0].pop==25&&g.sides[0].cash==M::initialCash,"player budget and population");
    check(!g.sides[0].earned&&!g.protocols[0].lossMerit,"allied attrition and mining aren't ours");
    auto& ledger=g.account(*hq);
    check(!ledger.cash&&!ledger.spent&&!ledger.earned&&g.sides[1].online()&&ledger.online(),"northern and central budgets isolated");
    auto* ally=g.find(m.southHQ);
    check(g.account(*ally).earned>0&&g.sides[1].earned>0,"actual hauling income");
    check(r.script.landed[1]==12&&r.script.flights.empty()&&r.script.chutes.empty(),"all dropped and planes departed");
    Run other(1);other.skip();
    check(other.g.frame==g.frame&&other.g.entities.size()==g.entities.size()&&other.g.fog==g.fog,"skipped intro has the same tick and sight");
    for(auto& e:g.entities){
        auto& v=other.g.entities[e.id-1];
        check(e.kind==v.kind&&e.p==v.p&&e.side==v.side&&e.hp==v.hp&&e.commandGroup==v.commandGroup&&
              e.order.type==v.order.type&&e.order.dest==v.order.dest,"skipped intro changes the mission");
    }
}

void officers(){
    Run r(3);r.skip();
    auto& g=r.g;auto& m=r.m;
    check(m.occupation.level==3&&m.centre.level==2&&m.south.level==2,"independent levels");
    int defenders=g.detachments[2].pop;
    auto* port=g.find(m.portHQ);
    auto* south=g.find(m.southHQ);
    g.hit(port->id,0,0,Hit::Orbital,500000);
    check(g.find(m.portHQ)&&g.find(m.portHQ)->hp==1,"objective survives preliminary bombardment");
    Entity *soldier=nullptr,*works=nullptr;
    for(auto& e:g.entities)if(e.commandGroup==D::South&&e.ready()){
        if(e.kind==K::Rifle||e.kind==K::Tank)soldier=&e;
        if(e.kind==K::Factory)works=&e;
    }
    if(!soldier){r.next(260);for(auto& e:g.entities)if(e.commandGroup==D::South&&e.ready()&&militaryUnit(e.kind))soldier=&e;}
    check(soldier&&works&&south,"allied army is present");
    auto order=soldier->order;
    auto shipments=m.south.production;
    check(!g.give(Group{soldier->id},{Act::Move,M::fleet})&&soldier->order.dest==order.dest&&
          !g.use(soldier->id)&&!g.board(Group{soldier->id},m.transports.front()),"no orders to allied forces");
    check(!g.rally(works->id,M::front)&&!g.cancel(works->id,0)&&!g.sell(works->id),"allied supply under independent control");
    auto before=g.account(*south).earned;
    r.next(90*20);
    check(g.winner==-1&&m.stage==Stage::Channel,"there is time to learn");
    check(g.account(*south).earned>before&&g.account(*south).spent==0&&g.sides[1].spent==0&&
          g.sides[0].cash==M::initialCash&&m.south.production>shipments&&m.centre.production>10,
          "free reinforcements use active lines, keep mining money separate");
    check(m.occupation.calls>m.centre.calls&&m.centre.orders>20&&m.south.orders>20&&
          m.centre.skills+m.south.skills>0,"native combat planners must act, not just record decisions");
    check(g.account(*south).losses>0&&g.sides[1].losses>0,"active battlefield while the player waits");
    check(g.detachments[2].pop==defenders&&!g.detachments[2].cash&&m.occupation.production==0,"fixed garrison");
    for(auto& e:g.entities)if(e.alive&&e.commandGroup==D::Occupation){
        check(e.queue.empty(),"no occupation queue");
        if(!building(e.kind)){
            P district=M::port;
            for(auto& post:m.outposts)if(std::find(post.troops.begin(),post.troops.end(),e.id)!=post.troops.end())
                district=post.lookout;
            check(g.grid.landRegion(e.p)==g.grid.landRegion(district),"each garrison stays on its assigned island");
        }
    }
    for(Id id:m.transports)g.hit(id,0,1,Hit::Orbital,500000);
    r.next(1);
    check(g.winner==1&&!m.result.empty(),"losing both engineer teams explains the loss");
}
void sabotage(){
    Run r(1);r.skip();auto& g=r.g;auto& m=r.m;
    auto* drum=g.find(m.oil);
    check(drum&&drum->drum()&&Campaign::blastChain(g,*drum).size()==19,"fuel chain from the seaward drum");
    check(g.sides[1].online()&&g.account(*g.find(m.portHQ)).online(),"both grids powered");
    g.hit(m.oil,0,0,Hit::Cannon,300);
    g.refresh();
    check(r.script.burned(g)==19&&!g.sides[1].online()&&m.alivePlants(g)==0,"real fuel chain brings down the power yard");
    check(g.account(*g.find(m.portHQ)).online()&&g.account(*g.find(m.southHQ)).online(),"independent base power");
    r.next(1);
    check(!m.portTakenAt&&m.stage==Stage::Channel&&g.winner<0,"sabotage cannot skip reclamation");
}

// Fork the captured-port state and sink the carrier. All subsequent commands
// use standard production and targeting, even after the reveal has expired.
void helicopterFallback(const Run& r){
    auto copy=std::make_unique<Game>(r.g);
    auto script=r.script;
    auto& g=*copy;auto& m=*script.north;
    auto tick=[&]{g.tick();script.step(g);g.sounds.clear();};
    g.hit(g.first(0,K::Carrier)->id,0,1,Hit::Orbital,500000);
    for(int i=0;i<400;++i)tick();
    check(std::none_of(g.scans.begin(),g.scans.end(),[&](const Beacon& s){return s.source==m.portHQ;}),
          "temporary reveal ended before building the helicopter");
    check(!g.first(0,K::Carrier)&&g.train(0,K::Gunship),"lost carrier can be replaced by helicopter support");
    for(int i=0;i<360&&!g.first(0,K::Gunship);++i)tick();
    auto* helicopter=g.first(0,K::Gunship);
    check(helicopter&&helicopter->playerOwned()&&helicopter->p.z< -100,"player helicopter from captured airport");
    auto id=helicopter->id;
    check(g.give(Group{id},{Act::Move,M::beach}),"approach the north apron");
    for(int i=0;i<360&&g.find(m.oil)&&g.find(id)&&!close(g.find(id)->p,M::beach,2);++i)tick();
    auto* oil=g.find(m.oil);
    check(oil&&g.shown(*oil)&&g.give(Group{id},{Act::Attack,M::fuel,m.oil}),
          "direct shot at fuel after scan expiry");
    for(int i=0;i<240&&!m.blackOut;++i)tick();
    check(m.blackOut&&g.winner<0&&m.stage==Stage::Pincer,"airfield backup route to blackout");
}

// End to end, exclusively through public player inputs. Both defenders and
// the friendly southern army are fully simulated for the entire playthrough.
void passage(int difficulty){
    Run r(difficulty);r.skip();auto& g=r.g;auto& m=r.m;
    auto march=[&](int slot,P p,Act act=Act::Move){return g.give(m.team(g,slot),{act,p});};
    auto ability=[&](int slot,P p){
        int total=0;for(auto id:m.team(g,slot))total+=g.use(id,p);return total;
    };
    check(march(1,M::gate,Act::Advance)==9,"all ships, scouts and transports underway");
    for(int i=0;i<105*20&&m.stage==Stage::Channel;++i){
        r.next(1);
        for(auto id:m.flotilla)if(auto* u=g.find(id);u&&u->kind==K::Scout)
            if(!g.offshore(u->p)){
                std::cerr<<"scout "<<u->id<<" position "<<u->p.x<<","<<u->p.z<<" shore "<<g.arena.shore(u->p)<<" frame "<<g.frame<<'\n';
                check(false,"amphibious escorts must not cut through the land battle");
            }
    }
    check(m.stage==Stage::Beach&&m.escaped&&m.bearing==5,"convoy reached port in reasonable time");
    int engaged=0,volleys=0;
    for(auto& post:m.outposts){
        if(post.engagedAt)++engaged;
        for(auto id:post.troops){
            auto& e=g.entities.at(id-1);
            if(e.lastFire>0)++volleys;
            check(e.commandGroup==D::Occupation&&g.grid.landRegion(e.p)==g.grid.landRegion(post.lookout),
                  "eastern pickets belong to the port commander and stay on their island");
        }
    }
    std::cout<<"East channel: "<<engaged<<" alerts, "<<volleys<<" firing units.\n";
    check(engaged>=2&&volleys>=1,"ambush must engage passing ships under the port officer");
    check(g.sides[0].losses>0,"strait should threaten the player");
    check(ability(2,M::quay)==2,"both landers respond to one order");
    check(g.find(m.transports[0])->order.approach!=g.find(m.transports[1])->order.approach,"independent berths");
    check(march(3,M::cover)==1,"carrier reached the bay");
    const int startTick=g.frame;
    for(int i=0;i<260&&!close(g.first(0,K::Carrier)->p,M::assembly,39.f);++i)r.next(1);
    check(ability(3,M::assembly)==1,"covering salvo from the carrier");
    while(!m.landingAt&&g.frame-startTick<300)r.next(1);
    check(m.stage==Stage::TakePort&&m.landingAt,"landing completed");
    r.go(m.landingAt+150);
    check(m.team(g,6).size()==4&&m.team(g,7).size()==12,"both squads unloaded");
    check(march(7,{7,-132},Act::Advance)==12,"assault group");
    r.go(startTick+210);march(3,{8,-104});
    r.go(m.landingAt+299);
    check(g.shown(*g.find(m.portHQ)),"combat group has reconnoitred the HQ");
    check(g.give(m.team(g,6),{Act::Engineer,M::port,m.portHQ})==1,"only one engineer consumed");
    for(int i=0;i<440&&!m.portTakenAt;++i)r.next(1);
    check(m.stage==Stage::Power&&m.portTakenAt&&g.find(m.portHQ)->playerOwned(),"reclaim command post");
    check(g.sides[0].cash==10000&&g.first(0,K::Airfield)&&g.first(0,K::Barracks),"captured production sites");
    check(g.minerAt(16)&&g.minerAt(17)&&g.count(0,K::Hauler)==2,"both port mines have crews");
    if(difficulty==1)helicopterFallback(r);
    check(g.technology(0)==2&&g.built(0,K::Academy),"port academy active");
    for(K k:{K::Rifle,K::Marksman,K::Tank,K::Gun,K::Hauler,K::Lander,K::Sub,K::Gunship,K::Mariner}){
        if(!g.requirement(0,k).empty())std::cerr<<"unavailable "<<ix(k)<<'\n';
        check(g.requirement(0,k).empty(),"access to selected equipment at all four branches");
    }
    for(K k:{K::Sapper,K::Mortar,K::MCV,K::Siege,K::Cruiser,K::Carrier,K::Seeker,K::Sentinel,
              K::Lab,K::Citadel,K::Orbital,K::Pulse}){
        check(g.restriction(0,k)&&!g.train(0,k),"research cannot unlock the entire roster");
        check(g.sides[0].cash==10000,"no debit on restricted orders");
    }
    check(g.producer(0,K::Rifle)->playerOwned(),"allied queue is never auto-selected");
    check(march(3,M::strike)==1,"move through the channel to north apron");
    r.next(160);
    for(int i=0;i<30*20&&g.first(0,K::Carrier)&&g.first(0,K::Carrier)->cooldown>0;++i)r.next(1);
    auto* flagship=g.first(0,K::Carrier);
    check(flagship&&dist(flagship->p,M::fuel)<=maxSkillRange(K::Carrier),"recommended position in drone range");
    for(auto id:m.plants)if(auto* power=g.find(id))
        check(power->gap(flagship->p)>flagship->range(),"all plants beyond autonomous fire range");
    check(m.stage==Stage::Power&&r.script.burned(g)==0&&g.sides[1].online(),
          "automatic fire at the recommended firing position must not pre-empt the lesson");
    check(ability(3,M::fuel)==1,"strike fuel by carrier");
    for(int i=0;i<360&&!m.blackOut;++i)r.next(1);
    check(m.blackOut&&m.stage==Stage::Pincer&&r.script.burned(g)==19,"blackout opens southern counterattack");
    check(r.script.request(g,M::power),"seize the northern flank with paratroopers");
    r.next(220);check(r.script.landed[0]==6,"first reinforcement touched down");
    march(8,g.arena.bases[1],Act::Advance);
    r.next(80);check(r.script.request(g,M::power),"second sortie");
    r.next(220);check(r.script.landed[0]==12,"second flight landed outside mobile AA range");march(8,g.arena.bases[1],Act::Advance);
    r.next(3600);
    check(g.sides[0].earned>0&&g.sides[0].cash==M::initialCash+g.sides[0].earned,"port miners pay the player");
    check(g.winner==0&&m.stage==Stage::Victory&&!g.find(m.centralHQ)&&g.find(m.southHQ),"win by pincer");
    std::cout<<"North level "<<difficulty<<" completed in "<<g.frame<<" ticks, "<<m.south.decisions
             <<" southern / "<<m.centre.decisions<<" opposing decisions.\n";
}
void arsenal(){
    Run r(1);r.skip();
    Game& g=r.g;
    // Give each side a full research chain, funds, working power and an
    // otherwise fully charged launcher. No routes around the chapter ban.
    for(int side=0;side<=1;++side){
        g.sides[side].cash=100000;
        for(K k:{K::Academy,K::Lab,K::Base,K::Barracks,K::Factory,K::Airfield,K::Shipyard})
            if(!g.built(side,k))g.spawn(side,k,{4,25});
        g.sides[side].power=2000;
        for(K k:{K::Orbital,K::Pulse}){
            check(g.missing(side,k)==K::None&&!g.train(side,k)&&g.restriction(side,k),"superweapon construction forbidden");
            auto id=g.spawn(side,k,{2,30});auto* e=g.find(id);e->cooldown=0;
            check(!g.powered(*e)&&!g.use(id,M::port)&&g.missions.empty(),"even an existing superweapon cannot launch");
        }
    }
    check(g.technology(0)==2&&!g.train(0,K::Hero)&&!g.train(0,K::Bomber),"technology cap survives a captured lab");
    check(g.train(0,K::Rifle)&&g.train(0,K::Tank)&&g.train(0,K::Cutter)&&g.train(0,K::Gunship),
          "limited tech is usable for all four branches");
    Run fresh(1);fresh.skip();
    check(fresh.g.sides[0].cash==10000&&fresh.g.sides[0].earned==0&&!fresh.g.minerAt(16)&&!fresh.g.minerAt(17),
          "only player reclamation can activate the mines");
    auto standard=std::make_unique<Game>(1,true);
    for(int n=0;n<kinds;++n)check(!standard->restriction(0,K(n))&&!standard->restriction(1,K(n)),"no changes to normal games");
}
}
int main(int argc,char** argv){
    try{
        if(argc==1){coast();story();officers();sabotage();arsenal();}
        else passage(std::stoi(argv[1]));
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
