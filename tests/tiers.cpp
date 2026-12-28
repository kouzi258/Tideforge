#include "save.hpp"
#include "baselines.hpp"
#include <iostream>
#include <array>
#include <stdexcept>

using namespace forge;
namespace {
void expect(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
void restored(bool blitz,int level,int plan,bool field=false){
    auto g=std::make_unique<Game>(level,true,false,false,true,false,false,Faction::Gale,
        Faction::Seawall,false,false,blitz);
    g->fundOpening(12739);
    g->nativePlan=plan;
    g->fieldScreen=field;
    if(field)g->nextFootScout=537;
    expect(g->sides[0].cash==g->sides[1].cash,"uneven budgets");
    g->begin();
    for(int i=0;i<101;++i)g->tick();
    auto bytes=packSave(*g,{});
    auto other=unpackSave(bytes);
    expect(other.game&&other.game->nativePlan==plan&&other.game->blitz==blitz,"lost opening on restore");
    expect(other.game->openingCash==g->openingCash,"lost public budget");
    expect(other.game->fieldScreen==field&&other.game->nextFootScout==g->nextFootScout,"lost scouting schedule");
    for(int i=0;i<87;++i){g->tick();other.game->tick();}
    expect(replaySignature(*g)==replaySignature(*other.game),"continued AI diverged");
    expect(packSave(*g,{},true)==packSave(*other.game,{},true),"canonical restore divergence");
}
void contestHouse(int leader,bool modern,bool queued){
    auto game=std::make_unique<Game>(-1,true,false,false,true);
    auto& g=*game;
    g.garrisonRace=modern;
    g.begin();
    auto& h=g.houses.front();
    const auto target=h.id;
    P at=h.p;
    Group reservation;
    for(int i=0;i<7;++i)
        reservation.push_back(g.spawn(leader,K::Rifle,at+P{15.f,float(i-3)*1.5f}));
    auto first=g.spawn(1-leader,K::Rocket,at+P{-2.2f,0});
    auto late=g.spawn(leader,K::Rifle,at+P{2.2f,0});
    g.refresh();
    const Order enter{Act::Garrison,at,target};
    if(queued)expect(g.give(reservation,{Act::Move,at+P{12,3}})==7,"queued approach missing");
    expect(g.give(reservation,enter,queued)==6,"failed per-side reservation limit");
    expect(g.houseSeats(h,leader)==0&&g.give(Group{late},enter)==0,"overbooked house");
    expect(g.houseSeats(h,1-leader)==(modern?6:0),"reservation leaked across teams");
    expect(g.give(Group{first},enter)==int(modern),"race rule not respected");
    expect(h.side<0&&h.passengers.empty(),"issuing order captured house");
    auto reload=unpackSave(packSave(g,{}));
    expect(reload.game&&reload.game->garrisonRace==modern,"lost rule on restore");
    if(!modern)return;
    for(int i=0;i<3;++i){g.tick();reload.game->tick();}
    expect(replaySignature(g)==replaySignature(*reload.game),"contested house diverged on reload");
    expect(h.side==1-leader&&h.passengers.size()==1&&h.passengers.front()==first,"first arrival lost race");
    expect(g.houseSeats(h,1-leader)==5,"enemy's old orders blocked winner");
    expect(g.give(Group{late},enter)==0,"enemy re-entered an occupied house");
}
void evade(bool approach,bool revealed,int level){
    auto g=std::make_unique<Game>(level,true);
    g->nativePlan=Game::Watch;
    auto rig=g->first(0,K::MCV)->id;
    auto ref=g->spawn(1,K::Refinery,{50,-15});
    int mine=0;
    g->find(ref)->rallyMine=mine;
    auto id=g->spawn(1,K::Hauler,{38,-9});
    auto* truck=g->find(id);auto* driver=g->find(rig);
    truck->order={Act::Mine,g->arena.mines[mine].p,0,mine};
    truck->home=truck->order.refinery=ref;truck->cargo=Ore::value;
    driver->moving=true;driver->p=truck->p-P{6,0};
    driver->previous=driver->p-(approach?P{.2f,0}:P{0,.2f});
    g->opponentFog.fill(revealed?2:0);
    expect(driver->canCrush(*truck),"fixture must be a real threat");
    g->harvesterGuardAI();
    if(level<2||!approach||!revealed){
        expect(truck->order.type==Act::Mine&&truck->orders.empty(),"feint or hidden vehicle caused false flight");
        return;
    }
    expect(truck->order.type==Act::Move&&truck->orders.size()==1&&truck->orders.back().leg==Leg::ResumeMine,
          "collision must trigger one side-step");
    expect(g->minerAt(mine)==truck&&truck->cargo==Ore::value,"avoiding must retain mine and cargo");
    g->harvesterGuardAI();expect(truck->orders.size()==1,"repeated response duplicated orders");
}
void recon(){
    auto g=std::make_unique<Game>(3,true);
    g->nativePlan=Game::Pressure;
    auto silo=g->spawn(0,K::Orbital,{-30,16});
    g->find(silo)->deploy=2; // A finished superweapon broadcasts publicly.
    g->opponentFog.fill(0);
    expect(!g->knowsOrbitalAI(),"hidden superweapon appeared in build logic");
    g->opponentFog[World::id(g->find(silo)->p)]=2;
    g->trackSitesAI();expect(g->knowsOrbitalAI(),"missed visible superweapon");
    g->opponentFog.fill(0);g->hit(silo,0,1,Hit::Cannon,100000);
    g->frame=1;g->clock=timeStep;
    g->trackSitesAI();expect(g->knowsOrbitalAI(),"forgot sighting when weapon destroyed under fog");
    g->opponentFog.fill(2);g->trackSitesAI();
    expect(!g->knowsOrbitalAI(),"revisited empty footprint still believed occupied");
}
// A hidden, older refinery must not mask the one actually in front of a scout.
// Empty patrols do not spend a whole wave timer when waiting for cover.
void sortie(bool protectedRoute){
    auto g=std::make_unique<Game>(3,true);
    g->nativePlan=Game::Watch;g->begin();
    g->frame=3001;g->clock=g->frame*timeStep;
    g->brain.next=g->expert.next=500;
    g->brain.sortie=0;g->brain.visited=false;
    g->spawn(1,K::Base,{46,16});
    g->spawn(0,K::Refinery,{-42,17});
    P mark{-32,-13};
    g->spawn(0,K::Refinery,mark);
    Id flight=g->spawn(1,K::Gunship,{43,20});
    P battery=mark+P{6,0};
    g->spawn(0,K::Sam,battery);
    g->refresh();
    g->opponentFog.fill(0);
    g->opponentFog[World::id(mark)]=2;
    if(protectedRoute)g->opponentFog[World::id(battery)]=2;
    g->tick();
    auto* unit=g->find(flight);
    if(protectedRoute){
        expect(!g->brain.airOrders&&g->brain.sortie<g->clock+8,"waiting patrol spent an entire sortie");
        expect(unit->order.type!=Act::Advance||!close(unit->order.dest,mark,6),"single helicopter sent into flak");
    }else{
        expect(unit->order.type==Act::Advance&&close(unit->order.dest,mark,4),"visible refinery masked by an unknown refinery");
    }
}
void crossing(int level,bool enemy){
    auto game=std::make_unique<Game>(level,true,false,false,true);
    auto& g=*game;
    g.nativePlan=Game::Pressure;
    auto publicTown=std::find_if(g.houses.begin(),g.houses.end(),[](const Entity& h){
        return close(h.p,{-6,-40},17);
    });
    expect(publicTown!=g.houses.end(),"crossing fixture");
    if(enemy)publicTown->side=0;
    g.opponentFog.fill(0);
    auto pick=[&](){
        Group team;
        for(auto& e:g.entities)if(e.side==1&&infantry(e.kind))team.push_back(e.id);
        g.coverCrossingAI(team);
    };
    pick();pick();
    Group detail;
    for(const auto& e:g.entities)if(e.side==1&&e.order.type==Act::Move&&close(e.order.dest,publicTown->p,8))
        detail.push_back(e.id);
    expect(int(detail.size())==std::max(0,level-1),"hidden ownership or repeated orders changed detail");
    g.opponentFog[World::id(publicTown->p)]=2;
    g.clock=25;
    pick();
    for(Id id:detail){
        auto& o=g.find(id)->order;
        if(enemy)expect(o.type==Act::Move&&!close(o.dest,publicTown->p,20),"lost crossing continued into fire");
        else expect(o.type==Act::Garrison&&o.target==publicTown->id,"failed to occupy sighted town");
    }
}
void missingScout(bool active){
    auto engine=std::make_unique<Game>(2,true);
    auto& g=*engine;
    g.fieldScreen=active;
    g.nativePlan=Game::Watch;
    g.brain.core=g.arena.bases[0];
    g.sides[1].cash=0;
    g.frame=800;g.clock=g.frame*timeStep;
    g.expert.nextScout=0;
    g.expert.baseSeen=-999;
    g.hit(g.first(1,K::Scout)->id,0,0,Hit::Cannon,100000);
    expect(!g.count(1,K::Scout),"fixture did not remove the scout");
    g.spawn(1,K::Base,g.arena.bases[1]);
    g.spawn(1,K::Refinery,g.arena.mines[1].pad);
    g.refresh();g.opponentFog.fill(0);
    g.brain.next=0;
    g.bot();
    if(!active){
        expect(!g.expert.scout&&!g.nextFootScout,"old game assigned foot patrol");
        return;
    }
    auto* u=g.find(g.expert.scout);
    expect(u&&u->kind==K::Rifle&&u->order.type==Act::Move,"no foot patrol after loss");
    expect(g.nextFootScout>g.frame&&!u->orders.empty(),"missing return order or cooldown");
    auto id=u->id;
    auto when=g.nextFootScout;
    g.expert.scout=0;
    g.expert.nextScout=0;
    g.brain.next=0;
    g.bot();
    expect(!g.expert.scout&&g.nextFootScout==when,"repeated foot patrol before cooldown");
    expect(g.find(id)&&g.find(id)->order.type==Act::Move,"lost ongoing scout order");
}
void purchases(){
    auto g=std::make_unique<Game>(3,true);
    g->nativePlan=Game::Watch;
    g->spawn(1,K::Barracks,{43,-19});g->spawn(1,K::Airfield,{46,8});
    g->spawn(1,K::Refinery,{43,19});g->spawn(1,K::Academy,{38,-10});g->refresh();
    auto shipId=g->spawn(0,K::Cruiser,{0,12});
    g->opponentFog.fill(0);
    expect(g->counterUnitAI(K::Rifle)!=K::Mariner,"invisible cruiser affected production");
    g->opponentFog[World::id(g->find(shipId)->p)]=2;
    expect(g->counterUnitAI(K::Rifle)==K::Mariner,"anti-shipping response absent");
    g->difficulty=0;
    expect(g->counterUnitAI(K::Rifle)==K::Rifle,"practice unexpectedly using expert mix");
}
}
int main(){
    try{
        recon();missingScout(false);missingScout(true);purchases();sortie(false);sortie(true);
        for(int team:{0,1})for(bool modern:{false,true})for(bool queue:{false,true})contestHouse(team,modern,queue);
        for(int n=0;n<4;++n){
            crossing(n,true);crossing(n,false);
            evade(false,true,n);evade(true,false,n);evade(true,true,n);
            restored(false,n,n+1);restored(true,n,4-n);
            if(n>=2)restored(false,n,n+1,true);
        }
        std::cout<<"Tier rotation, visibility, mine safety and save continuation passed.\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
